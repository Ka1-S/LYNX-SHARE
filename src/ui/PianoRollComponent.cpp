#include "core/NoteFinePitch.h"
#include "ui/QuickPick.h" // (round 190zp-c)
#include "ui/MenuCustomUi.h" // round 190tr (#300)
#include "engine/SafeText.h"
#include "ui/KeyText.h" // round 190uv (issue #393)
#include "ui/ShotShowing.h"
#include "core/HoverReadout.h" // round 190tb
#include "core/ArrowKeys.h" // round 190tb
#include "core/InputExtras.h" // round 190yw (J-undo: the LYNX extra "pianoRoll.undoItems")
#include "engine/SafeWrite.h"
#include "ui/WorkflowExtras.h" // round 190pf (the chord highlight switch)
#include "ui/FlMods.h"
#include "ui/Motion.h"
#include "ui/FileChoosers.h"
#include "ui/PianoRollComponent.h"
#include "ui/QuickPick.h" // (round 190zp-c)

#include "core/SelectionKeep.h"
#include "core/ZoomAnchor.h"
#include "core/RackOps.h"
#include "core/MuteKeys.h"
#include "core/RulerGestures.h" // round 190nq (#227)
#include "ui/ChordHelper.h"
#include "ui/MixerComponent.h"
#include "ui/PaintAB.h"
#include "core/ChordReadout.h"
#include "core/ClipLoopOps.h"
#include "core/RowBands.h"
#include "core/PastePlace.h"
#include "ui/WindowClipboard.h" // issue #232 stage 2 (round 190nz)
#include "core/LayoutStyle.h"
#include "core/EscClose.h" // round 190td (D1)
#include "core/TrackOnly.h"
#include "core/KeyMap.h"
#include "ui/ShortcutManager.h"
#include "core/NoteNames.h"

#include "core/TransportEdit.h"
#include "ui/UiTrace.h"
#include "ui/TextCache.h"

#include "core/EditorPolish.h"
#include "core/MagicLasso.h"
#include "core/EventEdit.h"
#include "core/MarkerPlan.h"
#include "core/NoteEdit.h"
#include "core/FlSettings.h"
#include "core/Details190mr.h"
#include "core/NoteTools.h"
#include "core/ScaleDetect.h"
#include "core/Mpe.h"
#include "core/NoteCurves.h"
#include "core/NoteConditions.h"
#include "core/NoteChance.h"
#include "core/DrawMode.h"
#include "core/Rack.h"

#include <array>
#include <cstdlib>
#include "engine/MidiFileIo.h"
#include "engine/Mp3Format.h"
#include "core/PianoRollTools.h"
#include "ui/BrowserComponent.h"
#include "ui/Dialogs.h"
#include "ui/MidiClipboard.h"
#include "ui/MidiToolsPanel.h"
#include "ui/ToolWindow.h"
#include "engine/Text.h"

#include <optional>
#include <tuple>
#include "ui/AutomationUi.h"
#include "ui/EventEditor.h"
#include "ui/HintBar.h"
#include "platform/Paths.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx
{
namespace
{
bool isBlackKey (int key)
{
    const auto n = key % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

// Round 190jo (design190ia FM-15 / FM-16): FL's note, lit from the top (its upper part +6 %, the rest -4 % of its colour,
// after FL's top-to-bottom gradient) with a 1 px edge at 72 % of it, radius 2 (one flat fill on rows under 8 px); `edge`: the state's outline (selected, hovered),
// transparent for the note's own edge. The label is dark on a light note and light on a dark one (≥ 4.5:1 on the
// velocity range of LYNX's red), bold, at the small text size.
void paintNoteBody (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge, float corner = 2.0f)
{
    // (perf: two solid fills instead of a gradient, whose brush the Direct2D renderer makes again for every note; the
    // upper half lighter reads as FL's top-lit note)
    g.setColour (fill.withMultipliedBrightness (0.96f));
    g.fillRoundedRectangle (r, corner);
    if (r.getHeight() >= 8.0f)
    {
        g.setColour (fill.withMultipliedBrightness (1.06f));
        g.fillRect (juce::Rectangle<float> (r.getX() + 1.0f, r.getY() + 1.0f, r.getWidth() - 2.0f, std::floor (r.getHeight() * 0.45f)));
    }
    g.setColour (edge.isTransparent() ? fill.withMultipliedBrightness (0.72f) : edge);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

juce::Colour noteLabelColour (juce::Colour fill)
{
    return fill.getPerceivedBrightness() > 0.5f ? theme::colour::bg0 : theme::colour::textPrimary;
}

juce::Font noteLabelFont (int rowHeight)
{
    return theme::font (juce::jmin (theme::type::small, gesture::labelHeight (rowHeight) - 1.0f), true);
}

// FL-style name: key 60 = C5.
juce::String keyName (int key)
{
    return juce::String (notenames::keyName (key)); // Settings › General › Note names (round 165f)
}

// (round 190ea: never out of range: an empty pattern when a hand-built song has none; an edit keeps one first)
const Pattern& currentPattern (const Song& s)
{
    return s.activePattern();
}

Pattern& currentPattern (Song& s)
{
    return s.activePattern();
}

// "\t" + the key map's shortcut of `id` for a menu item (empty when unbound or no key map is connected)
juce::String keyText (const std::string& id)
{
    return PianoRollComponent::shortcutText ? PianoRollComponent::shortcutText (id) : juce::String();
}

struct NamedIntervals
{
    const char* name;
    std::vector<int> intervals;
};

const std::vector<NamedIntervals>& chords()
{
    static const std::vector<NamedIntervals> list {
        { TR_NOOP ("Note"), { 0 } }, { TR_NOOP ("Major"), { 0, 4, 7 } }, { TR_NOOP ("Minor"), { 0, 3, 7 } },     { "Dim", { 0, 3, 6 } },
        { "Aug", { 0, 4, 8 } },    { "Sus2", { 0, 2, 7 } },      { "Sus4", { 0, 5, 7 } },      { "7", { 0, 4, 7, 10 } },
        { "Maj7", { 0, 4, 7, 11 } }, { "m7", { 0, 3, 7, 10 } }, { "m9", { 0, 3, 7, 10, 14 } }, { TR_NOOP ("Octave"), { 0, 12 } },
    };
    return list;
}

const std::vector<notetools::ScaleInfo>& scales()
{
    return notetools::scales();
}

// a detected chord in the chosen note names (Settings › General, round 165f): "Do m7/Mib"; "" when none
juce::String chordName (const std::vector<int>& keys)
{
    // FL's own names (round 181b, core/ChordReadout.h): the same for the panel, this readout and the bubble
    if ((int) keys.size() < chordread::minKeys || (int) keys.size() > chordread::maxKeys)
        return {};
    std::array<std::string, 12> notes;
    for (int pc = 0; pc < 12; ++pc)
    {
        auto name = juce::String (notenames::pitchName (pc));
        if (name.endsWithChar ('#'))
            name = name.dropLastCharacters (1) + juce::String::charToString ((juce::juce_wchar) 0x266F);
        else if (name.length() > 1 && name.endsWithChar ('b'))
            name = name.dropLastCharacters (1) + juce::String::charToString ((juce::juce_wchar) 0x266D);
        notes[(std::size_t) pc] = name.toStdString();
    }
    chordread::NameOptions options;
    options.notes = &notes;
    const auto named = chordread::nameKeys (keys, options);
    const auto text = lynx::utf8text::toJuce (named.text);
    return named.novelty ? tr (text) : text;
}

// View › Background waveform (round 168g): one for every editor, like FL's (PTR_DAT_015e2698 / DAT_016ba824)
struct BackgroundWave
{
    juce::File file;
    std::vector<float> lo, hi; // per peak block
    double sampleRate = 44100.0;
    std::int64_t samples = 0;
    static constexpr int perPeak = 256;
};

std::shared_ptr<const BackgroundWave>& backgroundWave()
{
    static std::shared_ptr<const BackgroundWave> wave;
    return wave;
}

bool& backgroundWaveOn()
{
    static bool on = false;
    return on;
}

bool isScoreFile (const juce::File& f) { return f.hasFileExtension ("fsc"); }
bool isMidiFile (const juce::File& f) { return f.hasFileExtension ("mid;midi"); }

} // namespace


// Live's Randomization Amount slider: a 38 x 13 box, 1 px #111111 edge, the value's share of 127 filled teal (#007383)
// over #242424, the number in the middle [SHOT live-01-velocity-lane.png x 566…603, y 980…992]. Drag up / down or the
// wheel change it; typed digits then Enter set it and randomize (manual 10.5.12), Escape forgets them.
class PianoRollComponent::LiveAmountBox final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onEnter;
    LiveAmountBox()
    {
        setWantsKeyboardFocus (true);
        setTitle (tr ("Randomization Amount"));
        setTooltip (tr ("Randomization Amount: velocities move up or down by up to this much (drag, or type a number and press Enter)"));
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds();
        g.setColour (juce::Colour (0xff111111));
        g.fillRect (r);
        const auto inner = r.reduced (1);
        g.setColour (juce::Colour (0xff242424));
        g.fillRect (inner);
        const auto value = typed.isNotEmpty() ? juce::jlimit (0, 127, typed.getIntValue()) : PianoRollComponent::liveRandomizeAmount;
        g.setColour (juce::Colour (0xff007383));
        g.fillRect (inner.withWidth (juce::roundToInt ((float) inner.getWidth() * (float) value / 127.0f)));
        g.setColour (typed.isNotEmpty() ? juce::Colour (0xffffad56) : juce::Colour (0xffb0b0b0));
        g.setFont (theme::font (theme::type::caption));
        textcache::drawText (g, typed.isNotEmpty() ? typed : juce::String (value), r, juce::Justification::centred, false);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        dragFrom = PianoRollComponent::liveRandomizeAmount;
        grabKeyboardFocus();
    }
    void mouseDrag (const juce::MouseEvent& e) override { set (dragFrom - e.getDistanceFromDragStartY() / 2); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        set (PianoRollComponent::liveRandomizeAmount + (w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0));
    }
    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto c = key.getTextCharacter();
        if (c >= '0' && c <= '9' && typed.length() < 3)
        {
            typed << juce::String::charToString (c);
            repaint();
            return true;
        }
        if (key.isKeyCode (juce::KeyPress::backspaceKey) && typed.isNotEmpty())
        {
            typed = typed.dropLastCharacters (1);
            repaint();
            return true;
        }
        if (key.isKeyCode (juce::KeyPress::returnKey) && typed.isNotEmpty())
        {
            typeForCheck (typed);
            return true;
        }
        if (key.isKeyCode (juce::KeyPress::escapeKey) && typed.isNotEmpty())
        {
            typed.clear();
            repaint();
            return true;
        }
        return false;
    }
    void focusLost (FocusChangeType) override
    {
        typed.clear();
        repaint();
    }
    // the value typed and validated with Enter: set, then the notes randomized
    void typeForCheck (const juce::String& text)
    {
        typed.clear();
        set (text.getIntValue());
        if (onEnter != nullptr)
            onEnter();
    }

private:
    void set (int v)
    {
        v = juce::jlimit (1, 127, v);
        if (v != PianoRollComponent::liveRandomizeAmount)
        {
            PianoRollComponent::liveRandomizeAmount = v;
            repaint();
        }
    }
    juce::String typed;
    int dragFrom = 0;
};

PianoRollComponent::PianoRollComponent (AudioEngine& e)
    : engine (e)
{
    gpuPlayhead.onHidden = [this] { repaint (playheadColumn (playheadTick)); }; // (round 190ip: painted again)
    knownMode = (int) engine.getSong().mode; // (round 192e)
    knownOpenCount = engine.getOpenCount();
    auto sender = [this] (int channel, int key, float velocity, bool on) { engine.sendLiveNote (channel, key, velocity, on); };
    previewNotes.setSender (sender);
    listenNotes.setSender (sender);
    setWantsKeyboardFocus (false);
    ui::menukey::refuseSyntheticClick (*this); // round 190yv (a11yKeyboard 4d044a): a right-click erases notes here
    setMouseClickGrabsKeyboardFocus (false);

    for (auto* bar : std::initializer_list<juce::ScrollBar*> { &hBar, &vBar })
    {
        bar->addListener (this);
        bar->setAutoHide (false);
        addAndMakeVisible (bar);
    }

    // the overview strip is the horizontal scroller (FL's Piano Roll has its preview bar on top)
    hBar.setVisible (false);
    // issue #336 (round 190sk): the wheel over the vertical bar scrolls as it does over the notes
    vBar.onWheel = [this] (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) { mouseWheelMove (e.getEventRelativeTo (this), wheel); };
    overview.paintContent = [this] (juce::Graphics& g, juce::Rectangle<float> area, double total) { paintOverview (g, area, total); };
    overview.onChange = [this] (double start, double length) {
        const auto width = (double) gridArea().getWidth();
        pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, width / juce::jmax (1.0, length));
        scrollTicks = juce::jmax (0.0, start);
        updateScrollBars();
        repaint();
    };
    overview.onShowAll = [this] { zoomAll(); };
    addAndMakeVisible (overview);
    addAndMakeVisible (overviewGapBlock); // (round 190uo; transparent: the Piano roll paints the band; a press there is no ruler or strip press)

    grid::fillEditorBox (snapBox);
    snapBox.setTooltip (tr ("Piano Roll snap (magnet): \"Main\" follows the snap in the toolbar, or pick this window's own; hold Alt while dragging to ignore it"));
    ui::setQuickTip (snapBox, tr ("Piano Roll snap"));
    snapBox.setWantsKeyboardFocus (false);
    snapBox.setMouseClickGrabsKeyboardFocus (false);
    snapBox.onChange = [this] { resized(); repaint(); }; // (round 190wt: the box follows its text's width)
    addAndMakeVisible (snapBox);
    // round 190hr: the reference's grid value and menu (docked only)
    liveGridButton.setConnectedEdges (0);
    liveGridButton.setTooltip (trKeys ("Grid: adaptive or fixed, narrower ({0}) or wider ({1}), triplet ({2}), snap ({3}), fixed / adaptive ({4})",
                                       { ui::keytext::action ("pianoRoll.liveGridNarrower"), ui::keytext::action ("pianoRoll.liveGridWider"),
                                         ui::keytext::action ("pianoRoll.liveGridTriplet"), ui::keytext::action ("pianoRoll.liveGridSnap"),
                                         ui::keytext::action ("pianoRoll.liveGridFixed") }));
    liveGridButton.onClick = [this] {
        liveGridMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&liveGridButton));
    };
    addChildComponent (liveGridButton);

    tools.onChange = [this] (EditTool) {
        stopListening();
        updateCursor (juce::ModifierKeys::currentModifiers);
    };
    tools.onZoomMenu = [this] (juce::Component& button) { // (round 190mp, DE-74)
        quickZoomMenu ("pianoRoll.", [this] (const std::string& id) { return runAction (id); }, shortcutText, false)
            .showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&button));
    };
    addAndMakeVisible (tools);

    channelBox.setTooltip (tr ("Channel being edited (marked: has notes in this pattern); \"All\" at the top edits every channel's notes at once. Wheel: channels with notes; Ctrl+wheel: all; right-click: open the channel's instrument"));
    channelBox.onRightClick = [this] { openTargetChannelInstrument(); }; // (issue #481)
    channelBox.setWantsKeyboardFocus (false);
    channelBox.setMouseClickGrabsKeyboardFocus (false);
    channelBox.onChange = [this] {
        if (channelBox.getSelectedId() == allChannelsId)
        {
            setAllChannels (true);
            return;
        }
        const auto channel = channelBox.getSelectedId() - 1;
        setAllChannels (false);
        if (channel >= 0 && channel < (int) engine.getSong().channels.size() && channel != engine.getSelectedChannel())
            engine.setSelectedChannel (channel);
    };
    channelBox.onStep = [this] (int direction, bool all) {
        setAllChannels (false);
        stepChannel (direction, ! all);
    };
    addAndMakeVisible (channelBox);

    ghostButton.setClickingTogglesState (true);
    ghostButton.setToggleState (showGhosts, juce::dontSendNotification);
    ghostButton.setOnColour (theme::colour::bg6);
    ghostButton.setIconColourWhenOn (theme::colour::textPrimary);
    ghostButton.setFlat (true);
    refreshGhostKeys ([] (const std::string& id) { return ui::keytext::action (id.c_str()); }); // (round 190zp-c: from the key map)
    ui::setQuickTip (moreButton, tr ("Note tools"));
    ui::setQuickTip (scaleSnapButton, tr ("Snap to scale"));
    ghostButton.onClick = [this] {
        showGhosts = ghostButton.getToggleState();
        repaint();
    };
    ghostButton.onRightClick = [this] { // FL: the ghost notes button's menu picks the channels (round 166d)
        ghostChannelsMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&ghostButton));
    };

    moreButton.setFlat (true);
    moreButton.setTooltip (tr ("Note operations, left-edge resizing and MIDI import/export"));
    moreButton.onClick = [this] { showMoreMenu(); };

    scaleSnapButton.setOnColour (theme::colour::bg6);
    scaleSnapButton.setIconColourWhenOn (theme::colour::accent);
    scaleSnapButton.setFlat (true);
    scaleSnapButton.setTooltip (tr ("Snap notes to the scale: new and moved notes, and incoming MIDI, land on the chosen scale"));
    scaleSnapButton.onClick = [this] { setScaleSnap (! scaleSnap); };

    // Follow (FL: "Auto scrolling"): the view pages along with the playhead while the pattern plays
    followButton.setOnColour (theme::colour::bg6);
    followButton.setIconColourWhenOn (theme::colour::accent);
    followButton.setFlat (true);
    followButton.setClickingTogglesState (false);
    followButton.setToggleState (EditorGlobals::get().isFollowing (true), juce::dontSendNotification);
    followButton.setTooltip (tr ("Follow: the Piano Roll scrolls along with the playhead while this pattern plays; off, you can look around freely"));
    ui::setQuickTip (followButton, tr ("Follow the playhead"));
    followButton.onClick = [this] { runAction ("pianoRoll.follow"); };

    playButton.setFlat (true);
    playButton.setClickingTogglesState (false);
    // issue #560 (round 193b): while playing it is the main play button's pause (a click then pauses), green on its
    // neighbours' pressed fill (the icon had the accent on the default fill, the accent too, and could not be seen)
    playButton.setIconColourWhenOn (theme::colour::ledOn);
    playButton.setOnColour (theme::colour::bg6);
    playButton.setTooltip (tr ("Play / pause the pattern  [RMB] stop and go back to where playback started (again: to the pattern start)"));
    playButton.onClick = [this] { if (onPlayPause) onPlayPause(); };
    playButton.onRightClick = [this] { if (onPlayRightClick) onPlayRightClick(); };

    for (auto* b : { &playButton, &ghostButton, &scaleSnapButton, &moreButton, &followButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (*b);
    }

    for (int i = 0; i < (int) chords().size(); ++i)
    {
        chordBox.addItem (tr (chords()[(std::size_t) i].name), i + 1);
        if (i == 0) // round 190nu (LYNX extra, discussion #105): the clicked degree's chord in the key of its region
            chordBox.addItem (tr ("Scale degree chord"), degreeStampId);
    }
    chordBox.setSelectedId (1, juce::dontSendNotification);
    chordBox.onPopup = [this] { return stampMenu(); }; // (round 190nu: FL's stamp button opens the Stamp menu; the options of the degree chord on top)
    chordBox.setTooltip (tr ("Clicking creates this chord (the clicked note is the root)"));

    // scale: root x type
    for (int s = 0; s < (int) scales().size(); ++s)
    {
        if (s == 0)
        {
            scaleBox.addItem (tr (scales()[0].name), 1);
            // FL's View › Scale highlighting › Automatic (round 190jv, core/ScaleDetect.h): the key guessed from the notes
            scaleBox.addItem (tr ("Automatic"), autoScaleId);
            continue;
        }

        for (int root = 0; root < 12; ++root)
            scaleBox.addItem (tr ("{0} {1}", { juce::String (notenames::pitchName (root)), tr (scales()[(std::size_t) s].name) }), s * 100 + root + 1);
    }
    scaleBox.setSelectedId (1, juce::dontSendNotification);
    scaleSnapButton.setEnabled (false); // until a scale is chosen
    scaleBox.setTooltip (tr ("Highlights the notes of a scale") + "\n" + tr ("Right-click a menu item to choose it and keep the menu open"));
    // issue #203 (round 190ll): the FL layout's click opens FL's Scale highlighting menu (root and scale apart). Round 190ri:
    // a right-click on an item chooses it and leaves the menu open, as FL's menus do, so root and scale go in one visit
    scaleBox.rightClickKeepsOpen = true;
    scaleBox.onPopup = [this] { return scaleHighlightMenu(); };
    // docked (Clip-launch: Live's Clip View Scale; Simple: BandLab's Smart View): a root box and a scale box
    for (int root = 0; root < 12; ++root)
        scaleRootBox.addItem (juce::String (notenames::pitchName (root)), root + 1);
    scaleNameBox.addItem (tr (scales()[0].name), 1);
    scaleNameBox.addItem (tr ("Automatic"), autoScaleId);
    for (int s = 1; s < (int) scales().size(); ++s)
        scaleNameBox.addItem (tr (scales()[(std::size_t) s].name), s * 100);
    scaleRootBox.setTooltip (tr ("Root note"));
    scaleNameBox.setTooltip (tr ("Highlights the notes of a scale"));
    scaleRootBox.onChange = [this] {
        splitRoot = juce::jlimit (0, 11, scaleRootBox.getSelectedId() - 1);
        if (scaleIndex() > 0)
            setScale (splitRoot, scaleIndex());
    };
    scaleNameBox.onChange = [this] {
        const auto id = scaleNameBox.getSelectedId();
        if (id == autoScaleId)
            setAutoScale (true);
        else
            setScale (scaleIndex() > 0 ? scaleRoot() : splitRoot, id >= 100 ? id / 100 : 0);
    };
    for (auto* box : { &scaleRootBox, &scaleNameBox })
    {
        box->setWantsKeyboardFocus (false);
        box->setMouseClickGrabsKeyboardFocus (false);
        addChildComponent (box);
    }
    refreshScaleBoxes();

    // round 170e: an icon (FL's slide tool is one) instead of the word "Slide"
    slideButton.setClickingTogglesState (true);
    slideButton.setTooltip (tr ("New notes are \"slide\" notes: the currently sounding note glides to them (808 glide)"));
    ui::setQuickTip (slideButton, tr ("Slide notes"));
    slideButton.setWantsKeyboardFocus (false);
    slideButton.setMouseClickGrabsKeyboardFocus (false);
    slideButton.setOnColour (theme::colour::bg6);
    slideButton.setIconColourWhenOn (theme::colour::accent);
    slideButton.setFlat (true);
    addAndMakeVisible (slideButton);
    // issue #523 (round 190zs-B): FL's Porta toggle (TEventEditForm.PortaBtn, hint "Portamento", key O) beside Slide
    portaButton.setClickingTogglesState (true);
    portaButton.setTooltip (tr ("New notes are \"porta\" notes: they glide from the note before them (portamento)"));
    ui::setQuickTip (portaButton, tr ("Porta notes"));
    portaButton.setWantsKeyboardFocus (false);
    portaButton.setMouseClickGrabsKeyboardFocus (false);
    portaButton.setOnColour (theme::colour::bg6);
    portaButton.setIconColourWhenOn (theme::colour::accent);
    portaButton.setFlat (true);
    addAndMakeVisible (portaButton);
    ui::setQuickTip (chordBox, tr ("Chord stamp"));
    ui::setQuickTip (scaleBox, tr ("Scale"));
    chordBox.iconLit = [this] { return chordBox.getSelectedId() > 1; };
    scaleBox.iconLit = [this] { return scaleIndex() > 0; };

    colourButton.setTooltip (trKeys ("Note color: new notes get this color. Click: choose it, color the selection ({0}), "
                                     "select by color ({1})",
                                     { ui::keytext::action ("pianoRoll.colourSelected"), ui::keytext::action ("pianoRoll.selectByColour") }));
    ui::setQuickTip (colourButton, tr ("Note color"));
    colourButton.setWantsKeyboardFocus (false);
    colourButton.setMouseClickGrabsKeyboardFocus (false);
    colourButton.onClick = [this] { showColourMenu(); };
    addAndMakeVisible (colourButton);

    chordLabel.setJustificationType (juce::Justification::centred);
    chordLabel.setFont (theme::font (theme::type::caption, true));
    chordLabel.setColour (juce::Label::textColourId, theme::colour::textPrimary);
    chordLabel.setTooltip (tr ("Chord: the chord of the keys held on the MIDI keyboard or the typing piano, else of the selected notes"));
    // issue #523 (round 190zs-B): while it shows no chord it is part of the empty strip, which drags the window (the frame
    // takes only presses on the editor itself): it takes clicks (for its tip) only while it names a chord
    chordLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (chordLabel);

    // "Show chord name for selection" (round 168g): FL shows it as a hint 16 px into the editor's top-left corner
    chordBubble.setJustificationType (juce::Justification::centred);
    chordBubble.setFont (theme::font (theme::type::body, true));
    chordBubble.setColour (juce::Label::textColourId, theme::colour::textPrimary);
    chordBubble.setColour (juce::Label::backgroundColourId, theme::colour::bg4.withAlpha (0.94f));
    chordBubble.setColour (juce::Label::outlineColourId, theme::colour::accent.withAlpha (theme::alpha::strong));
    chordBubble.setInterceptsMouseClicks (false, false);
    addChildComponent (chordBubble);

    for (auto* box : { static_cast<IconComboBox*> (&chordBox), static_cast<IconComboBox*> (&scaleBox) })
    {
        box->setWantsKeyboardFocus (false);
        box->setMouseClickGrabsKeyboardFocus (false);
        box->onChange = [this] {
            publishScale();
            refreshScaleBoxes(); // (issue #203: the docked root / scale boxes show the choice)
            if (auto* helper = dynamic_cast<ChordHelperPanel*> (chordHelper.getComponent())) // (round 190ty: its key hint)
                helper->refresh();
            scaleSnapButton.setEnabled (scaleIndex() > 0);
            if (rows.count < 128 || foldToScale)
                updateKeyRows(); // the folded rows follow the scale
            repaint();
        };
        addAndMakeVisible (box);
    }

    addNoteLanes();
    laneBox.beforePopup = [this] { refreshLaneList(); };
    laneBox.setTooltip (tr ("What the bottom lane edits"));
    laneBox.setSelectedId (1, juce::dontSendNotification);
    laneBox.setWantsKeyboardFocus (false);
    laneBox.setMouseClickGrabsKeyboardFocus (false);
    laneBox.onChange = [this] {
        if (const auto id = laneBox.getSelectedId(); id >= 1 && id <= laneLast)
            lastNoteLane = id;
        // (round gap190og: the Live footer comes and goes with the Velocity lane; round 190wt: the chooser's width follows
        // its choice)
        resized();
        repaint();
    };
    addAndMakeVisible (laneBox);
    // round gap190og (detail-047): Live's Velocity Controls (shown by resized only in the docked Live look)
    liveRandomize.setButtonText (tr ("Randomize"));
    liveRandomize.setTooltip (tr ("Randomize: the selected notes' velocities (all the notes with none selected) move at random by up to the amount beside it"));
    liveRandomize.setWantsKeyboardFocus (false);
    liveRandomize.onClick = [this] { liveRandomizeVelocity(); };
    addChildComponent (liveRandomize);
    liveRandomAmount = std::make_unique<LiveAmountBox>();
    liveRandomAmount->onEnter = [this] { liveRandomizeVelocity(); };
    addChildComponent (*liveRandomAmount);
    // round 190on (P10): "+" adds a lane above (only while stacked lanes are offered; core/StackedLanes.h)
    addLaneButton.setTooltip (tr ("Add a lane above (stacked lanes, LYNX)"));
    addLaneButton.setWantsKeyboardFocus (false);
    addLaneButton.setMouseClickGrabsKeyboardFocus (false);
    addLaneButton.onClick = [this] { addStackedLane(); };
    addChildComponent (addLaneButton);

    setOpaque (true); // paints every pixel: nothing behind it is redrawn while scrolling

    engine.addChangeListener (this);
    EditorGlobals::get().addChangeListener (this);
    refreshChannelBox();
    showingTimer = std::make_unique<ui::TimerWhileShowing> (*this, static_cast<juce::Timer&> (*this), 30); // (stopped while hidden; round 174f)
}

PianoRollComponent::~PianoRollComponent()
{
    stopListening();
    previewNotes.releaseAll();
    EditorGlobals::get().removeChangeListener (this);
    engine.removeChangeListener (this);
}

juce::Rectangle<int> PianoRollComponent::gridArea() const
{
    return getLocalBounds().withTrimmedLeft (keyboardWidth).withTrimmedTop (headerHeight)
        .withTrimmedRight (scrollBarSize).withTrimmedBottom (velocityHeight + eventPaneBarArea().getHeight() + liveFooterHeight());
}

// Round gap190og (detail-047): Live's footer under the editor lanes holds the Velocity Controls; LYNX draws it while the
// dock shows the Velocity lane in the Live look (elsewhere 0: the Pattern layout's Piano roll and the FL look stay as they are)
int PianoRollComponent::liveFooterHeight() const
{
    return liveNotes() && ! mpeStacked && velocityHeight >= 24 && laneBox.getSelectedId() == laneVelocity ? liveFooterBar : 0;
}

void PianoRollComponent::liveFooterCheck()
{
    if (liveFooterHeight() != laidFooter)
    {
        resized();
        repaint();
    }
}

void PianoRollComponent::liveRandomizeVelocity()
{
    // the selected notes, or every note of the channel shown when none is selected (manual 10.5.12)
    const auto target = selectionOrAll();
    if (target.empty())
        return;
    const auto amount = liveRandomizeAmount;
    const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt();
    editNotes ([&target, amount, seed] (Pattern& p) { cliploop::randomizeVelocity (p, target, amount, seed); });
    repaint();
}

juce::Rectangle<int> PianoRollComponent::eventPaneArea() const
{
    const auto grid = gridArea();
    return { grid.getX(), grid.getBottom() + eventPaneBarArea().getHeight(), grid.getWidth(), velocityHeight };
}

juce::Rectangle<int> PianoRollComponent::velocityArea() const
{
    if (! laneAreaOverride.isEmpty())
        return laneAreaOverride;
    if (stacked.empty())
        return eventPaneArea();
    return laneAreas().back();
}

// --- round 190on (research190oe P10): stacked controller lanes (core/StackedLanes.h) --------------------------------------

std::vector<juce::Rectangle<int>> PianoRollComponent::laneAreas() const
{
    const auto pane = eventPaneArea();
    if (stacked.empty())
        return { pane };
    std::vector<float> weights;
    for (const auto& l : stacked)
        weights.push_back (l->spec.weight);
    weights.push_back (bottomWeight);
    const auto heights = stackedlanes::heights (weights, pane.getHeight(), 0);
    std::vector<juce::Rectangle<int>> out;
    auto y = pane.getY();
    for (const auto h : heights)
    {
        out.push_back ({ pane.getX(), y, pane.getWidth(), h });
        y += h;
    }
    return out;
}

std::vector<std::pair<juce::Rectangle<int>, int>> PianoRollComponent::laneAreasForTests() const
{
    std::vector<std::pair<juce::Rectangle<int>, int>> out;
    const auto areas = laneAreas();
    for (std::size_t i = 0; i < areas.size(); ++i)
        out.push_back ({ areas[i], i < stacked.size() ? stackedLaneId (*stacked[i]) : laneBox.getSelectedId() });
    return out;
}

PianoRollComponent::LaneScope::LaneScope (PianoRollComponent& o, int index)
    : owner (o), savedId (o.laneOverride), savedPainting (o.paintingLane), savedArea (o.laneAreaOverride)
{
    owner.paintingLane = index;
    if (index >= 0)
        owner.enterLane (index);
    else
    {
        owner.laneOverride = 0;
        owner.laneAreaOverride = {};
    }
}

PianoRollComponent::LaneScope::~LaneScope()
{
    owner.laneOverride = savedId;
    owner.paintingLane = savedPainting;
    owner.laneAreaOverride = savedArea;
}

void PianoRollComponent::enterLane (int index)
{
    if (index < 0 || index >= (int) stacked.size())
    {
        laneOverride = 0;
        laneAreaOverride = {};
        return;
    }
    laneOverride = stackedLaneId (*stacked[(std::size_t) index]);
    laneAreaOverride = laneAreas()[(std::size_t) index];
}

int PianoRollComponent::stackedLaneId (const StackedLane& lane) const
{
    if (lane.spec.target)
    {
        const auto k = eventTargets.find (*lane.spec.target);
        return k < 0 ? laneVelocity : eventLaneIdBase + k;
    }
    return juce::jlimit (laneVelocity, laneVelocityRange, lane.spec.property);
}

juce::String PianoRollComponent::laneName() const
{
    if (laneOverride != 0)
        for (const auto& l : stacked)
            if (stackedLaneId (*l) == laneOverride)
                return l->box.getText();
    return laneBox.getText();
}

int PianoRollComponent::stackedLaneAt (juce::Point<int> p) const
{
    if (stacked.empty())
        return -1;
    const auto areas = laneAreas();
    for (std::size_t i = 0; i + 1 < areas.size(); ++i)
        if (areas[i].withX (0).withWidth (areas[i].getRight()).contains (p))
            return (int) i;
    return -1;
}

int PianoRollComponent::laneBoundaryAt (juce::Point<int> p) const
{
    if (stacked.empty() || p.x < keyboardWidth)
        return -1;
    const auto areas = laneAreas();
    for (std::size_t i = 0; i + 1 < areas.size(); ++i)
        if (std::abs (p.y - areas[i].getBottom()) <= 2 && areas[i].getRight() > p.x)
            return (int) i;
    return -1;
}

bool PianoRollComponent::stackingEnabled() const
{
    return stackedlanes::enabled (layoutstyle::current() == layoutstyle::Style::clipLaunch, stackedLanesExtra) && ! mpeStacked;
}

void PianoRollComponent::rebuildStackedBoxes()
{
    for (auto& l : stacked)
    {
        auto& box = l->box;
        box.clear (juce::dontSendNotification);
        box.addItem (tr ("Velocity"), laneVelocity);
        box.addItem (tr ("Pan"), lanePan);
        box.addItem (tr ("Fine pitch"), laneFinePitch);
        box.addItem (tr ("Release"), laneRelease);
        box.addItem (tr ("Mod X"), laneModX);
        box.addItem (tr ("Mod Y"), laneModY);
        box.addItem (tr ("Chance"), laneChance);
        box.addItem (tr ("Velocity range (LYNX)"), laneVelocityRange);
        addEventItems (box);
        box.setSelectedId (stackedLaneId (*l), juce::dontSendNotification);
    }
}

void PianoRollComponent::loadStackedLanes()
{
    for (auto& l : stacked)
    {
        removeChildComponent (&l->box);
        removeChildComponent (&l->close);
    }
    stacked.clear();
    stackingWas = stackingEnabled();
    if (stackingWas)
        for (const auto& spec : stackedlanes::fromText (stackedLanesSaved, &bottomWeight, laneVelocityRange))
        {
            auto lane = std::make_unique<StackedLane>();
            lane->spec = spec;
            stacked.push_back (std::move (lane));
        }
    for (auto& l : stacked)
    {
        auto* raw = l.get();
        raw->box.beforePopup = [this] { refreshLaneList(); };
        raw->box.setTooltip (tr ("What this lane edits"));
        raw->box.setWantsKeyboardFocus (false);
        raw->box.setMouseClickGrabsKeyboardFocus (false);
        raw->box.onChange = [this, raw] {
            const auto id = raw->box.getSelectedId();
            if (id >= eventLaneIdBase && id - eventLaneIdBase < (int) eventTargets.targets.size())
                raw->spec.target = eventTargets.targets[(std::size_t) (id - eventLaneIdBase)];
            else
            {
                raw->spec.target.reset();
                raw->spec.property = id;
            }
            saveStackedLanes();
            repaint();
        };
        raw->close.setTooltip (tr ("Remove this lane"));
        raw->close.setWantsKeyboardFocus (false);
        raw->close.setMouseClickGrabsKeyboardFocus (false);
        raw->close.onClick = [this, raw] {
            for (int i = 0; i < (int) stacked.size(); ++i)
                if (stacked[(std::size_t) i].get() == raw)
                {
                    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PianoRollComponent> (this), i] {
                        if (safe != nullptr)
                            safe->removeStackedLane (i);
                    });
                    return;
                }
        };
        addAndMakeVisible (raw->box);
        addAndMakeVisible (raw->close);
    }
    // the lanes' event targets are in the choosers' lists
    rebuildLaneBox (std::nullopt, true);
    rebuildStackedBoxes();
    layoutEventPane();
    resized();
    repaint();
}

void PianoRollComponent::stackedLanesChanged()
{
    loadStackedLanes();
}

void PianoRollComponent::saveStackedLanes()
{
    std::vector<stackedlanes::Lane> specs;
    for (const auto& l : stacked)
        specs.push_back (l->spec);
    stackedLanesSaved = stackedlanes::toText (specs, bottomWeight);
    if (EditorGlobals::get().onOptionsChanged)
        EditorGlobals::get().onOptionsChanged();
}

void PianoRollComponent::addStackedLane()
{
    if (! stackingEnabled() || (int) stacked.size() >= stackedlanes::maxAdded)
        return;
    // a property the lanes don't show yet (velocity, pan, mod X, mod Y, release, fine pitch, chance, then velocity again)
    int property = laneVelocity;
    for (const auto candidate : { laneVelocity, lanePan, laneModX, laneModY, laneRelease, laneFinePitch, laneChance })
    {
        const auto used = laneBox.getSelectedId() == candidate
                          || std::any_of (stacked.begin(), stacked.end(), [&] (const auto& l) { return ! l->spec.target && l->spec.property == candidate; });
        if (! used)
        {
            property = candidate;
            break;
        }
    }
    addStackedLaneForSnapshot (property);
}

void PianoRollComponent::addStackedLaneForSnapshot (int property, std::optional<AutomationTarget> target)
{
    std::vector<stackedlanes::Lane> specs;
    for (const auto& l : stacked)
        specs.push_back (l->spec);
    if ((int) specs.size() >= stackedlanes::maxAdded)
        return;
    stackedlanes::Lane lane;
    lane.property = property;
    lane.target = target;
    specs.insert (specs.begin(), lane); // (the new lane at the top: the lanes already there keep their places)
    stackedLanesSaved = stackedlanes::toText (specs, bottomWeight);
    loadStackedLanes();
    if (fitKeysToNotes) // (the docked editor grows its lanes' area, as its MPE tab does)
        layoutEventPane();
    saveStackedLanes();
}

void PianoRollComponent::removeStackedLane (int index)
{
    if (index < 0 || index >= (int) stacked.size())
        return;
    std::vector<stackedlanes::Lane> specs;
    for (int i = 0; i < (int) stacked.size(); ++i)
        if (i != index)
            specs.push_back (stacked[(std::size_t) i]->spec);
    stackedLanesSaved = stackedlanes::toText (specs, bottomWeight);
    loadStackedLanes();
    saveStackedLanes();
}

void PianoRollComponent::dragInLaneForSnapshot (int lane, int fromX, int toX, float from, float to)
{
    const auto areas = laneAreas();
    if (lane < 0 || lane >= (int) areas.size())
        return;
    const auto area = areas[(std::size_t) lane];
    const auto yOf = [&area] (float v) { return area.getBottom() - 2 - juce::roundToInt (v * (float) (area.getHeight() - 8)); };
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const auto event = [&] (int x, float v, juce::ModifierKeys mods) {
        const juce::Point<float> at ((float) x, (float) yOf (v));
        return juce::MouseEvent (source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, now, at, now, 1, false);
    };
    const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    mouseDown (event (fromX, from, left));
    mouseDrag (event (toX, to, left));
    mouseUp (event (toX, to, {}));
}

// --- the event editor's divider (round 190fz; FL's TQuickSplitter, the facts in core/EventPaneSplit.h) ---------------

namespace
{
juce::File eventPaneFile() { return platform::settingsFile ("piano-roll-event-pane.txt"); }
} // namespace

evpane::State& PianoRollComponent::eventPaneState()
{
    static evpane::State state = evpane::fromText (safewrite::loadTextLatest (eventPaneFile()).toStdString());
    return state;
}

void PianoRollComponent::saveEventPaneState()
{
    safewrite::saveSetting (eventPaneFile(), juce::String (evpane::toText (eventPaneState())));
}

juce::Rectangle<int> PianoRollComponent::eventPaneBarArea() const
{
    if (fitKeysToNotes) // the Clip-launch dock keeps its short fixed lane (Live's detail view; no divider there)
        return {};
    return { 0, eventPaneBarTop, getWidth(), evpane::barThickness };
}

void PianoRollComponent::layoutEventPane()
{
    if (fitKeysToNotes)
    {
        // (round 190jd: the MPE tab's lanes, 40 px each as Live's, + the "Show Lane" footer; at most half of the dock,
        // at least 22 px a lane, so the notes stay in view; core/MpeTab.h)
        if (mpeStacked)
            velocityHeight = mpetab::areaHeight (mpetab::countOf (mpeShownLanes), getHeight() - headerHeight);
        else if (! stacked.empty()) // round 190on (P10): 40 px a lane, as the MPE tab's, at most half of the dock
            velocityHeight = juce::jlimit (compactVelocityHeight, juce::jmax (compactVelocityHeight, (getHeight() - headerHeight) / 2), 40 * ((int) stacked.size() + 1));
        eventPaneBarTop = getHeight() - velocityHeight - liveFooterHeight();
        return;
    }
    // the bar's travel: from under the ruler (the grid folded away) to the bottom edge (the event editor folded away);
    // the remembered place is a fraction of it, so a taller or shorter window keeps the proportion (FL)
    const auto top = headerHeight, bottom = juce::jmax (headerHeight, getHeight() - evpane::barThickness);
    eventPaneBarTop = evpane::barTopOf (eventPaneState().aspect, top, bottom);
    velocityHeight = juce::jmax (0, getHeight() - eventPaneBarTop - evpane::barThickness);
}

void PianoRollComponent::eventPaneChanged()
{
    resized();
    repaint();
    ui::Hint hint; // FL's hint bar shows the place as a percentage while it changes ("80%")
    hint.value = juce::String (evpane::percentOf (eventPaneState().aspect)) + "%";
    ui::postHint (hint);
}

void PianoRollComponent::moveEventPaneBar (int y)
{
    if (fitKeysToNotes)
        return;
    const auto top = headerHeight, bottom = juce::jmax (headerHeight, getHeight() - evpane::barThickness);
    eventPaneState().aspect = evpane::aspectOf (evpane::clampBar (y, top, bottom), top, bottom);
    eventPaneChanged();
}

void PianoRollComponent::toggleEventPaneAlternate()
{
    if (fitKeysToNotes)
        return;
    const auto top = headerHeight, bottom = juce::jmax (headerHeight, getHeight() - evpane::barThickness);
    evpane::toggleAlternate (eventPaneState(), evpane::aspectOf (eventPaneBarTop, top, bottom));
    eventPaneChanged();
    saveEventPaneState();
}

void PianoRollComponent::resetEventPane()
{
    if (fitKeysToNotes)
        return;
    evpane::resetToDefault (eventPaneState());
    eventPaneChanged();
    saveEventPaneState();
}

double PianoRollComponent::tickToX (double tick) const
{
    return keyboardWidth + (tick - scrollTicks) * pixelsPerTick;
}

double PianoRollComponent::xToTick (int x) const
{
    return (x - keyboardWidth) / pixelsPerTick + scrollTicks;
}

int PianoRollComponent::keyToY (int key) const
{
    return headerHeight + rowFor (key) * rowHeight - scrollY;
}

int PianoRollComponent::rowFor (int key) const noexcept
{
    key = juce::jlimit (0, 127, key);
    const auto row = rows.rowOfKey[(std::size_t) key];
    return row >= 0 ? row : rows.rowOfKey[(std::size_t) rows.step (key, 0)]; // a folded key: the row above it
}

void PianoRollComponent::updateKeyRows()
{
    // keep the key at the top of the view where it is when the rows change (fold on/off, another scale)
    const auto topKey = yToKey (headerHeight);
    rows = ! padRows.empty() ? notetools::keyRowsOf (padRows) : notetools::keyRows (scaleRoot(), scaleIndex(), foldToScale);
    scrollY = juce::jlimit (0, juce::jmax (0, rows.count * rowHeight - gridArea().getHeight()), rowFor (topKey) * rowHeight);
    updateScrollBars();
    repaint();
}

std::vector<int> PianoRollComponent::wantedPadRows() const
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    if (! EditorGlobals::get().clipLaunchWorkflow || allChannels || channel < 0 || channel >= (int) song.channels.size()
        || ! rack::isDrumRack (song.channels[(std::size_t) channel]))
        return {};
    return rack::filledPadKeys (*rack::rackOf (song.channels[(std::size_t) channel].patcher));
}

void PianoRollComponent::syncPadRows()
{
    if (auto wanted = wantedPadRows(); wanted != padRows)
    {
        padRows = std::move (wanted);
        updateKeyRows();
    }
}

void PianoRollComponent::setFoldToScale (bool on)
{
    foldToScale = on;
    updateKeyRows();
}

int PianoRollComponent::yToKey (int y) const
{
    const auto row = juce::jlimit (0, juce::jmax (0, rows.count - 1), (y - headerHeight + scrollY) / rowHeight);
    return rows.keyOfRow[(std::size_t) row];
}

void PianoRollComponent::setKeyStyle (pianokeys::Style style)
{
    if (style == keyStyle)
        return;
    keyStyle = style;
    if (EditorGlobals::get().onOptionsChanged)
        EditorGlobals::get().onOptionsChanged(); // (the main window saves it and repaints the other editors)
    repaint();
}

int PianoRollComponent::keyboardKeyAt (int x, int y) const
{
    const auto key = yToKey (y);
    if (! pianokeys::whiteKeysMeet (keyStyle) || folded())
        return key;
    // "Piano keys" / FL's keys: right of a black key the white keys above and below it meet in the middle of its row
    const auto next = pianokeys::keyAt (keyStyle, key, y - keyToY (key), rowHeight, x, blackKeyWidth);
    return juce::isPositiveAndBelow (next, 128) && rows.shown (next) ? next : key;
}

std::int64_t PianoRollComponent::gridTicks() const { return gridTicksIn (sectionAt (juce::jmax (0.0, scrollTicks))); }

metergrid::Section PianoRollComponent::sectionAt (double tick) const
{
    const auto& song = engine.getSong();
    return metergrid::sectionAt (song, currentPattern (song), (std::int64_t) std::floor (tick));
}

double PianoRollComponent::halfOn (double tick, bool snapOn) const
{
    if (! snapOn)
        return tick;
    const auto s = sectionAt (tick);
    const auto on = tick + (double) gridTicksIn (s) / 2.0;
    return s.end == metergrid::forever ? on : juce::jmin (on, (double) s.end); // (a new signature starts on a line)
}

std::int64_t PianoRollComponent::gridTicksIn (const metergrid::Section& s) const
{
    if (liveGridOn()) // round 190hr: the reference's grid while docked in the Clip-launch detail view
        return liveGrid.snap ? std::max<std::int64_t> (1, livegrid::stepTicks (liveGrid, pixelsPerTick)) : 1;
    const auto& option = grid::resolve (snapBox);

    switch (option.kind)
    {
        case grid::Kind::none: return 1;
        case grid::Kind::ticks: return grid::fixedStep (option, s.beat());
        case grid::Kind::bar: return s.bar();
        case grid::Kind::screen:
        case grid::Kind::nearest: break;
    }

    return noteedit::screenStep (pixelsPerTick, s.bar(), 16.0, s.beat());
}

std::vector<std::int64_t> PianoRollComponent::snapCandidates() const
{
    // edges of this channel's notes (except the ones being dragged) and of the visible ghosts
    std::vector<std::int64_t> out;
    const auto& notes = currentPattern (engine.getSong()).notes;

    for (int i = 0; i < (int) notes.size(); ++i)
    {
        const auto& n = notes[(std::size_t) i];

        if ((! edits (n) && (! showGhosts || ! ghostShown (n.channel))) || std::find (dragIndices.begin(), dragIndices.end(), i) != dragIndices.end())
            continue;

        out.push_back (n.start);
        out.push_back (n.start + n.length);
    }

    return out;
}

std::int64_t PianoRollComponent::snap (double tick, bool enabled) const
{
    if (! enabled)
        return (std::int64_t) std::floor (tick);

    if (! liveGridOn() && grid::resolve (snapBox).kind == grid::Kind::nearest)
        if (const auto edge = noteedit::nearestOf (tick, snapCandidates(), 10.0 / pixelsPerTick))
            return *edge;

    const auto s = sectionAt (tick); // (counted from the signature's start, issue #504)
    return metergrid::lineBefore (s, tick, gridTicksIn (s));
}

std::int64_t PianoRollComponent::rulerTick (double tick, bool snapOn) const
{
    tick = juce::jmax (0.0, tick);
    if (snapOn && ! liveGridOn() && grid::resolve (snapBox).kind == grid::Kind::nearest)
        if (const auto edge = noteedit::nearestOf (tick, snapCandidates(), 10.0 / pixelsPerTick))
            return *edge;
    const auto s = sectionAt (tick); // (counted from the signature's start, issue #504)
    return metergrid::lineNearest (s, tick, snapOn ? gridTicksIn (s) : 1);
}

std::int64_t PianoRollComponent::newNoteLength() const
{
    const auto fixed = EditorGlobals::get().getDefaultNoteLength();
    return fixed > 0 ? fixed : lastLength;
}

std::int64_t PianoRollComponent::viewLengthTicks() const
{
    const auto& song = engine.getSong();
    const auto bar = song.barTicks();
    // pattern + 4 bars of headroom to grow
    return currentPattern (song).effectiveLength (song.meter()) + 4 * bar;
}

void PianoRollComponent::updateScrollBars()
{
    const auto grid = gridArea();
    const auto total = (double) viewLengthTicks();
    hBar.setRangeLimits (0.0, total, juce::dontSendNotification);
    hBar.setCurrentRange (scrollTicks, grid.getWidth() / pixelsPerTick, juce::dontSendNotification);
    vBar.setRangeLimits (0.0, (double) rows.count * rowHeight, juce::dontSendNotification);
    vBar.setCurrentRange (scrollY, grid.getHeight(), juce::dontSendNotification);
    scrollTicks = hBar.getCurrentRangeStart();
    scrollY = (int) vBar.getCurrentRangeStart();
    overview.minLength = grid.getWidth() / (maxPixelsPerTick);
    overview.setRange (total, scrollTicks, grid.getWidth() / pixelsPerTick);
}

void PianoRollComponent::setTitleBarInsets (int left, int right)
{
    if (left != titleInsetLeft || right != titleInsetRight)
    {
        titleInsetLeft = left;
        titleInsetRight = right;
        resized();
    }
}

void PianoRollComponent::resized()
{
    syncA11yNotes(); // (round 190zp-c: only with a screen reader)
    layoutEventPane(); // (round 190fz: the grid / event editor heights from the divider's place)
    const auto h = toolbarHeight - 6;
    auto bar = juce::Rectangle<int> (4 + titleInsetLeft, 3, juce::jmax (0, getWidth() - 8 - titleInsetLeft - titleInsetRight), h);

    // groups that don't fit in a narrow window are hidden (the tools and the grid always show). The menu button always
    // keeps its place: the optional groups only take what is left beside it (round 190j: on a 1024 px screen the
    // groups before it used up the bar and the Piano roll menu could not be opened).
    const auto reserved = h + 6;
    auto place = [&bar, reserved] (juce::Component& c, int width, bool optional = false) {
        const auto fits = ! optional || width <= bar.getWidth() - reserved;
        c.setVisible (fits);
        c.setBounds (fits ? bar.removeFromLeft (juce::jmin (width, bar.getWidth())) : juce::Rectangle<int>());
        bar.removeFromLeft (juce::jmin (6, bar.getWidth()));
    };

    place (playButton, h);
    place (channelBox, 150);
    place (tools, tools.getIdealWidth (h));
    if (liveGridOn()) // round 190hr: the reference's grid value in place of FL's snap box
    {
        snapBox.setVisible (false);
        liveGridButton.setButtonText (liveGrid.snap ? juce::String (livegrid::stepText (gridTicks(), liveGrid.triplet)) + juce::String::fromUTF8 (" \xe2\x96\xbe")
                                                    : tr ("Off") + juce::String::fromUTF8 (" \xe2\x96\xbe"));
        place (liveGridButton, 72);
    }
    else
    {
        liveGridButton.setVisible (false);
        if (snapBox.getWidth() <= 0) // (round 190wt: its text's width, measured with its label: lay the box out once first)
            snapBox.setSize (128, h);
        place (snapBox, grid::editorBoxWidth (snapBox));
    }
    place (ghostButton, h);
    place (followButton, h);
    // the scale comes before the groups left of it in a narrow window (nynsai, Discord 11-25; FL keeps its scale button at the
    // toolbar's left): they leave it the room of an icon and arrow, which opens the same menu (root note and scale)
    const auto keepForScale = pianoroll::compactChordBoxWidth + 6;
    const auto placeBeforeScale = [&place, &bar, reserved, keepForScale] (juce::Component& c, int width) {
        if (width <= bar.getWidth() - reserved - keepForScale)
            return place (c, width);
        c.setVisible (false);
        c.setBounds ({});
    };
    placeBeforeScale (slideButton, h);
    placeBeforeScale (portaButton, h); // (issue #523: FL's Porta toggle sits with Slide)
    placeBeforeScale (colourButton, h);
    // the chord stamp shrinks to its icon and arrow before it is hidden (discussion #10; FL's stamp is an icon button)
    placeBeforeScale (chordBox, 100 <= bar.getWidth() - reserved - keepForScale ? 100 : pianoroll::compactChordBoxWidth);
    const auto split = splitScaleBoxes() && 52 + 6 + 124 <= bar.getWidth() - reserved;
    if (split) // (issue #203: docked, the root and the scale apart, as Live's Clip View and BandLab)
    {
        scaleBox.setVisible (false);
        place (scaleRootBox, 52, true);
        place (scaleNameBox, 124, true);
    }
    else
    {
        scaleRootBox.setVisible (false);
        scaleNameBox.setVisible (false);
        place (scaleBox, 164 <= bar.getWidth() - reserved ? 164 : 100 <= bar.getWidth() - reserved ? 100 : pianoroll::compactChordBoxWidth, true);
    }
    if (split ? scaleNameBox.isVisible() : scaleBox.isVisible())
        place (scaleSnapButton, h, true);
    else
        scaleSnapButton.setVisible (false);
    place (moreButton, h);
    place (chordLabel, 84, true);
    // round 190on (P10): the stacked lanes follow the switch and the layout; with them offered, the "+" sits right of the
    // bottom lane's chooser and each added lane has its chooser and "×" (FL's single lane is unchanged otherwise)
    if (stackingWas != stackingEnabled())
        return loadStackedLanes(); // (it lays everything out again)
    const auto offered = stackingWas && velocityHeight >= 24 && ! mpeStacked;
    // (round 190qw: the "+" under the chooser, which keeps the keyboard's width: beside it the chooser was cut to "V...")
    // (round 190wt, audit W3 C-pianoRoll A05: "Velo..." at 100 %: the chooser overhangs into the lane, as FL's does, by what
    // its shown choice needs; the keyboard's width stays its least)
    // (measured with the box's own label once it is laid out)
    const auto buttonSide = 20;
    if (laneBox.getWidth() <= 0)
        laneBox.setBounds (2, velocityArea().getY() + 4, keyboardWidth - 4, 20);
    // (round 192c: not over an automation clip's lane: it hid the curve's first point, and the lane's title has the whole name)
    const auto chooserWidth = clipLaneIndex() >= 0 ? keyboardWidth - 4 : grid::comboWidthFor (laneBox, keyboardWidth - 4, keyboardWidth + 140);
    laneBox.setBounds (2, velocityArea().getY() + 4, chooserWidth, 20);
    addLaneButton.setBounds (2, velocityArea().getY() + 4 + 20 + 3, buttonSide, buttonSide);
    laidFooter = liveFooterHeight();
    if (const auto footer = laidFooter; footer > 0)
    {
        // Live's footer (capture x 500…559 the button, 566…603 the amount; both 13 px high, 3 px under the footer's line)
        const auto y = getHeight() - footer + 3;
        // (Live: the lane chooser sits in the footer, at its left; rollup 0.1.31 step 5: with stacked lanes offered, round
        // 190on's "+" stays beside it there, at the footer's size)
        const auto footerSide = 15;
        // (round 190zc, C-detailView eb7033: "Ve..." at 100 % in the Clip View: the chooser takes what its shown choice
        // needs, and Randomize moves right when it does)
        const auto least = keyboardWidth - 8 - (offered ? footerSide + 2 : 0);
        laneBox.setBounds (4, y - 1, least, 15);
        laneBox.setBounds (4, y - 1, grid::comboWidthFor (laneBox, least, least + 90), 15);
        addLaneButton.setBounds (laneBox.getRight() + 2, y - 1, footerSide, footerSide);
        liveRandomize.setBounds (juce::jmax (keyboardWidth + 22, (offered ? addLaneButton.getRight() : laneBox.getRight()) + 8), y, 60, 13);
        liveRandomAmount->setBounds (liveRandomize.getRight() + 6, y, 38, 13);
        liveRandomize.setVisible (true);
        liveRandomAmount->setVisible (true);
    }
    else
    {
        liveRandomize.setVisible (false);
        liveRandomAmount->setVisible (false);
    }
    laneBox.setVisible (velocityHeight >= 24 && ! mpeStacked); // (the event editor folded away: FL hides its target panel too; the MPE tab names its lanes)
    addLaneButton.setVisible (offered && (int) stacked.size() < stackedlanes::maxAdded);
    {
        const auto areas = laneAreas();
        for (std::size_t i = 0; i < stacked.size() && i < areas.size(); ++i)
        {
            const auto shown = offered && areas[i].getHeight() >= 22;
            stacked[i]->box.setBounds (2, areas[i].getY() + juce::jmin (4, (areas[i].getHeight() - 20) / 2), chooserWidth, 20);
            stacked[i]->close.setBounds (2 + chooserWidth + 2, stacked[i]->box.getY(), buttonSide, buttonSide);
            stacked[i]->box.setVisible (shown);
            stacked[i]->close.setVisible (shown);
        }
    }
    overview.setBounds (keyboardWidth, toolbarHeight, getWidth() - keyboardWidth - zoomWheelSize, overviewHeight - overviewGap);
    overviewGapBlock.setBounds (overview.getX(), overview.getBottom(), overview.getWidth(), overviewGap);
    vBar.setBounds (getWidth() - scrollBarSize, headerHeight, scrollBarSize, gridArea().getHeight());
    updateScrollBars();
}

void PianoRollComponent::squeezeToolbarForSnapshot (int pixels)
{
    setTitleBarInsets (titleInsetLeft, titleInsetRight + pixels);
}

void PianoRollComponent::scrollToNotes (bool fitPattern)
{
    const auto& song = engine.getSong();
    int low = 128, high = -1;

    for (const auto& n : currentPattern (song).notes)
        if (edits (n))
        {
            low = juce::jmin (low, n.key);
            high = juce::jmax (high, n.key);
        }

    refreshChannelBox();
    if (fitKeysToNotes && high >= 0 && gridArea().getHeight() > 0) // docked: every note's row in the short view, as far as the key height allows
    {
        const auto span = std::abs (rowFor (low) - rowFor (high)) + 3;
        rowHeight = juce::jlimit (gesture::minKeyHeight, undockedRowHeight, gridArea().getHeight() / span);
    }
    const auto centreKey = high >= 0 ? (low + high) / 2 : 66;
    scrollY = rowFor (centreKey) * rowHeight - gridArea().getHeight() / 2;
    // round 190xt (audit C-pianoRoll A02 / C04: the first view hid the top note under the ruler): the highest note keeps
    // one free row above it, as FL's first view; a range taller than the view shows from its top down
    if (high >= 0)
        scrollY = juce::jmin (scrollY, (rowFor (high) - 1) * rowHeight);
    scrollTicks = 0.0;

    // FL opens the Piano Roll with the whole pattern across the view (at least one bar)
    if (fitPattern && gridArea().getWidth() > 0)
    {
        const auto bar = (double) song.barTicks();
        const auto length = juce::jmax (bar, (double) currentPattern (song).effectiveLength (song.meter()));
        pixelsPerTick = juce::jlimit (4.0 / ticksPerStep, 64.0 / ticksPerStep, gridArea().getWidth() / length);
    }
    updateScrollBars();
    repaint();
}

std::pair<int, int> PianoRollComponent::notesInViewForTests() const
{
    const auto grid = gridArea();
    int in = 0, all = 0;
    for (const auto& n : currentPattern (engine.getSong()).notes)
        if (edits (n))
        {
            ++all;
            const auto y = keyToY (n.key), x = (int) std::lround (tickToX ((double) n.start));
            in += y >= grid.getY() && y < grid.getBottom() && x >= grid.getX() && x < grid.getRight() ? 1 : 0;
        }
    return { in, all };
}

// --- selection ---------------------------------------------------------------

std::vector<int> PianoRollComponent::chordIntervals() const
{
    const auto index = juce::jlimit (0, (int) chords().size() - 1, chordBox.getSelectedId() - 1);
    auto intervals = chords()[(std::size_t) index].intervals;
    // FL 2026's top-down stamp (REA round 153): the clicked key is the chord's highest note
    if (chordTopDown && intervals.size() > 1)
    {
        const auto top = *std::max_element (intervals.begin(), intervals.end());
        for (auto& i : intervals)
            i -= top;
        std::reverse (intervals.begin(), intervals.end()); // the clicked (top) note first: it leads the drag
    }
    return intervals;
}

// --- round 190nu: key regions and the Scale degree chord (core/KeyRegions.h) ------------------------------------------
keyregions::Degrees PianoRollComponent::scaleDegreesAt (std::int64_t tick) const
{
    const auto state = keyregions::stateAt (currentPattern (engine.getSong()), tick);
    if (state.kind == keyregions::State::key)
        return keyregions::degreesOf (state.value);
    if (state.kind == keyregions::State::none)
        return {};
    if (isAutoScale()) // (the guessed key: 0..11 major, 12..23 minor)
    {
        if (autoKey < 0)
            return {};
        return autoKey < 12 ? keyregions::Degrees { autoKey, { 0, 2, 4, 5, 7, 9, 11 } } : keyregions::Degrees { autoKey - 12, { 0, 2, 3, 5, 7, 8, 10 } };
    }
    if (scaleIndex() > 0)
        return { scaleRoot(), notetools::scales()[(std::size_t) scaleIndex()].intervals };
    return {};
}

std::vector<int> PianoRollComponent::stampKeys (int key, std::int64_t tick) const
{
    std::vector<int> out;
    const auto add = [&out] (int k) {
        if (k >= 0 && k <= 127 && std::find (out.begin(), out.end(), k) == out.end())
            out.push_back (k);
    };
    if (isDegreeStamp())
    {
        int root = key;
        const auto chord = keyregions::diatonicChord (scaleDegreesAt (tick), key, degreeSize, degreeInversion, root);
        if (chord.empty())
            add (key); // (no key here: a single note; the hint says so)
        else
        {
            // the root leads the drag, then the other notes from the lowest up
            const auto rootAt = std::find_if (chord.begin(), chord.end(), [] (int i) { return ((i % 12) + 12) % 12 == 0; });
            add (root + (rootAt != chord.end() ? *rootAt : 0));
            for (const auto i : chord)
                add (root + i);
        }
        return out;
    }
    const auto snapped = snapKey (key);
    for (const auto interval : chordIntervals())
        if (snapped + interval <= 127 && snapped + interval >= 0)
            add (snapKey (snapped + interval)); // with scale snap the chord follows the scale
    return out;
}

void PianoRollComponent::addKeyMarker (std::int64_t tick, const keyregions::State& state)
{
    engine.editSong ([tick, state] (Song& s) { keyregions::addKeyMarker (currentPattern (s), tick, state); });
    repaint();
}

void PianoRollComponent::addKeyRegion (std::int64_t from, std::int64_t to, const keyregions::State& state)
{
    engine.editSong ([from, to, state] (Song& s) { keyregions::addKeyRegion (currentPattern (s), from, to, state); });
    repaint();
}

int PianoRollComponent::scaleIndex() const
{
    const auto id = scaleBox.getSelectedId();
    return id <= 1 || id == autoScaleId ? 0 : id / 100;
}

int PianoRollComponent::scaleRoot() const
{
    const auto id = scaleBox.getSelectedId();
    return id <= 1 || id == autoScaleId ? 0 : (id % 100) - 1;
}

bool PianoRollComponent::inScale (int key) const
{
    if (isAutoScale()) // (round 190jv: the guessed key's scale; no guess, no key in it)
        return scaledetect::inScale (autoKey, key);
    return scaleIndex() > 0 && notetools::inScale (key, scaleRoot(), scaleIndex());
}

// FL's Automatic scale highlighting (round 190jv, core/ScaleDetect.h): FL guesses again after every edit and selection
// change; here the guess is made again when the song, the pattern, the channel or the selection changed since the last
// paint (no timer, nothing while idle)
void PianoRollComponent::updateAutoKey()
{
    if (! isAutoScale())
        return;
    const auto stamp = engine.getSongStamp();
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    if (autoKeyValid && stamp == autoKeyStamp && song.currentPattern == autoKeyPattern && channel == autoKeyChannel
        && allChannels == autoKeyAllChannels && selection == autoKeySelection)
        return;
    autoKeyValid = true;
    autoKeyStamp = stamp;
    autoKeyPattern = song.currentPattern;
    autoKeyChannel = channel;
    autoKeyAllChannels = allChannels;
    autoKeySelection = selection;
    autoKey = scaledetect::detect (currentPattern (song).notes, [this] (const Note& n) { return edits (n); },
                                   [this] (int i) { return isSelected (i); });
}

int PianoRollComponent::snapKey (int key) const
{
    return scalesnap::drawKey (snapScale(), key);
}

scalesnap::Scale PianoRollComponent::snapScale() const
{
    return { scaleRoot(), scaleIndex(), scaleSnap };
}

void PianoRollComponent::setScaleSnap (bool on)
{
    scaleSnap = on;
    scaleSnapButton.setToggleState (on, juce::dontSendNotification);
    publishScale();
    repaint();
}

// Issue #203 (round 190ll): the docked root / scale boxes show the scale box's choice (a root chosen while no scale is
// stays in the root box and goes with the scale picked next)
void PianoRollComponent::refreshScaleBoxes()
{
    const auto scale = scaleIndex();
    if (scale > 0)
        splitRoot = scaleRoot();
    scaleRootBox.setSelectedId (splitRoot + 1, juce::dontSendNotification);
    scaleNameBox.setSelectedId (isAutoScale() ? autoScaleId : scale > 0 ? scale * 100 : 1, juce::dontSendNotification);
    scaleRootBox.setEnabled (! isAutoScale()); // (Automatic guesses the root too)
}

void PianoRollComponent::publishScale()
{
    engine.setInputScale (scaleSnap ? scaleIndex() : 0, scaleRoot());
}

bool PianoRollComponent::isSelected (int index) const
{
    return std::binary_search (selection.begin(), selection.end(), index);
}

std::vector<int> PianoRollComponent::channelNotes() const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<int> out;

    for (int i = 0; i < (int) notes.size(); ++i)
        if (edits (notes[(std::size_t) i]) && rows.shown (notes[(std::size_t) i].key)) // (folded-away notes are left alone)
            out.push_back (i);

    return out;
}

std::vector<int> PianoRollComponent::selectionOrAll() const
{
    return selection.empty() ? channelNotes() : selection;
}

void PianoRollComponent::setSelection (std::vector<int> indices)
{
    std::sort (indices.begin(), indices.end());
    indices.erase (std::unique (indices.begin(), indices.end()), indices.end());
    selection = std::move (indices);
    repaint();
}

void PianoRollComponent::selectAll()
{
    setSelection (channelNotes());
}

void PianoRollComponent::selectAllWithTime()
{
    // FL's Select all (issue #558, round 192e): every note, and the time selection over the whole pattern (it ends on a bar
    // line): Ctrl+A, Ctrl+B repeats it on the beat. The Clip-launch layout selects the notes only, as before.
    selectAll();
    if (layoutstyle::current() == layoutstyle::Style::clipLaunch)
        return;
    const auto& song = engine.getSong();
    setTimeSelection (0, currentPattern (song).effectiveLength (song.meter()));
    timeFromAll = true;
}

bool PianoRollComponent::refuseFrozenEdit()
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    if (channel < 0 || channel >= (int) song.channels.size() || ! song.channels[(std::size_t) channel].freeze.on())
        return false;
    ui::postNotice ({ tr ("{0} is frozen: Unfreeze to edit ([RMB] on the channel, Unfreeze)", { lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) }), {} },
                    3000);
    return true;
}

void PianoRollComponent::editNotes (const std::function<void (Pattern&)>& edit, bool undoable)
{
    if (refuseFrozenEdit())
        return;
    // hotfix 0.1.31.2 (round 190ra; sidthenugget): notes drawn, pasted, moved or stretched past a set length take the
    // length with them, in whole bars (core/RackOps.h growSetLengthToNotes; a track clip starts one bar long, and its
    // stretched clip looped that bar with the new notes unheard)
    engine.editSong ([&edit] (Song& s) {
        auto& p = currentPattern (s);
        const auto endBefore = notesEnd (p);
        edit (p);
        growSetLengthToNotes (p, endBefore, s.barTicks());
    }, undoable);
    knownNoteCount = currentPattern (engine.getSong()).notes.size();
}

bool PianoRollComponent::dragNotesValid() const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    if (dragNote < 0 || dragNote >= (int) notes.size() || dragIndices.size() != dragOriginals.size()
        || std::find (dragIndices.begin(), dragIndices.end(), dragNote) == dragIndices.end())
        return false;
    return std::all_of (dragIndices.begin(), dragIndices.end(), [&notes] (int i) { return i >= 0 && i < (int) notes.size(); });
}

void PianoRollComponent::sortNotes()
{
    auto tracked = selection;
    tracked.push_back (dragNote);
    // only reorders: no undo step of its own needed
    engine.editSong ([&tracked] (Song& s) { noteedit::sortTracking (currentPattern (s), tracked); }, false);
    dragNote = tracked.back();
    tracked.pop_back();
    setSelection (tracked);
}

juce::Rectangle<float> PianoRollComponent::stretchHandle() const
{
    // a tab on the right end of the selection, vertically centred on it (clamped into the grid)
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::int64_t start = 0, end = 0;
    int top = -1, bottom = 128;
    bool any = false;

    for (auto i : selection)
    {
        if (i < 0 || i >= (int) notes.size() || ! edits (notes[(std::size_t) i]))
            continue;
        const auto& n = notes[(std::size_t) i];
        start = any ? juce::jmin (start, n.start) : n.start;
        end = any ? juce::jmax (end, n.start + n.length) : n.start + n.length;
        top = juce::jmax (top, n.key);
        bottom = juce::jmin (bottom, n.key);
        any = true;
    }

    if (! any || end <= start)
        return {};

    const auto grid = gridArea().toFloat();
    const auto x = (float) tickToX ((double) end);
    const auto y0 = (float) keyToY (top), y1 = (float) (keyToY (bottom) + rowHeight);
    const auto cy = juce::jlimit (grid.getY() + 10.0f, juce::jmax (grid.getY() + 10.0f, grid.getBottom() - 10.0f), (y0 + y1) * 0.5f);
    const auto r = juce::Rectangle<float> (x + 2.0f, cy - 9.0f, 9.0f, 18.0f);
    return grid.intersects (r) ? r : juce::Rectangle<float>();
}

void PianoRollComponent::drumPaintAt (juce::Point<int> p, bool snapOn)
{
    // one short hit per grid cell and key, on whatever key is under the mouse (FL's drum painting)
    const auto cell = juce::jmax<std::int64_t> (1, snapOn ? gridTicksIn (sectionAt (xToTick (p.x))) : ticksPerStep);
    const auto start = juce::jmax<std::int64_t> (0, snapOn ? snap (xToTick (p.x), true) : noteedit::snapDown (xToTick (p.x), cell));
    const auto key = snapKey (yToKey (p.y));

    if (start == lastDrumCell && key == lastDrumKey)
        return;

    lastDrumCell = start;
    lastDrumKey = key;
    const auto channel = engine.getSelectedChannel();

    if (polish::hasNoteInCell (currentPattern (engine.getSong()), channel, key, start, cell))
        return;

    Note n;
    noteTemplate.applyTo (n);
    n.start = start;
    n.length = cell;
    n.key = key;
    n.channel = channel;
    n.colour = noteColour;
    editNotes ([&n] (Pattern& pat) { noteedit::paste (pat, { n }, 0); });

    if (key != previewKey)
        previewEdit (key, n.velocity);
}

// --- painting ------------------------------------------------------------------

void PianoRollComponent::paintOverview (juce::Graphics& g, juce::Rectangle<float> area, double total)
{
    // the channel's notes across the whole view length, pitch mapped onto the strip's height; the part past
    // the pattern's end is darker; bar lines every bar (every 4 when they get dense)
    using namespace theme::colour;
    const auto& song = engine.getSong();
    const auto& pattern = currentPattern (song);
    const auto channel = engine.getSelectedChannel();
    const auto scale = area.getWidth() / juce::jmax (1.0, total);
    const auto bar = (double) song.barTicks();
    const auto end = (float) (pattern.effectiveLength (song.meter()) * scale);

    g.setColour (bg2);
    g.fillRect (area.withWidth (juce::jmin (area.getWidth(), end)));

    const auto every = bar * scale < 6.0 ? 4 : 1;
    g.setColour (gridBar.withAlpha (0.6f));
    if (metergrid::changes (pattern.markers)) // (issue #504: the pattern's own signatures)
    {
        for (const auto& b : metergrid::barsBetween (pattern.markers, song.meter(), 1, (std::int64_t) std::ceil (total)))
            if (b.tick > 0 && b.index % every == 0)
                g.fillRect ((float) (area.getX() + (double) b.tick * scale), area.getY(), 1.0f, area.getHeight());
    }
    else
        for (int b = every; b * bar < total; b += every)
            g.fillRect ((float) (area.getX() + b * bar * scale), area.getY(), 1.0f, area.getHeight());

    // round 192e: the time selection, also while the ruler shows another part: in Pattern mode only it plays
    if (timeFrom >= 0 && timeTo > timeFrom)
    {
        const auto x0 = (float) (area.getX() + (double) timeFrom * scale), x1 = (float) (area.getX() + juce::jmin (total, (double) timeTo) * scale);
        g.setColour (accent.withAlpha (theme::alpha::fill));
        g.fillRect (juce::Rectangle<float> (x0, area.getY(), juce::jmax (2.0f, x1 - x0), area.getHeight()));
        g.setColour (accent);
        g.fillRect (juce::Rectangle<float> (x0, area.getY(), juce::jmax (2.0f, x1 - x0), 1.5f));
    }

    int low = 128, high = -1;
    for (const auto& n : pattern.notes)
        if (edits (n))
        {
            low = juce::jmin (low, n.key);
            high = juce::jmax (high, n.key);
        }

    if (high < 0)
        return;

    const auto span = (float) juce::jmax (12, high - low + 1);
    const auto mid = (low + high) / 2.0f;
    const auto inner = area.reduced (0.0f, 2.0f);
    auto colour = accent;
    if (channel < (int) song.channels.size() && song.channels[(std::size_t) channel].colour != 0)
        colour = theme::tame (juce::Colour (song.channels[(std::size_t) channel].colour));
    colour = colour.interpolatedWith (textPrimary, 0.35f); // reads on the dark strip at any channel colour

    for (const auto& n : pattern.notes)
    {
        if (! edits (n))
            continue;

        const auto y = inner.getCentreY() - ((float) n.key - mid) / span * inner.getHeight();
        const auto x = area.getX() + (float) (n.start * scale);
        g.setColour (n.muted ? colour.withAlpha (0.35f) : colour);
        g.fillRect (x, juce::jlimit (inner.getY(), inner.getBottom() - 2.0f, y - 1.0f),
                    juce::jmax (1.0f, (float) (n.length * scale) - 0.5f), 2.0f);
    }
}

int PianoRollComponent::initialTimeSegments()
{
    // round 190zy-C: LYNX_PR_TIME_SEGMENTS=<0..4> sets the start value for measurements (--paintbench reads no ui-options.txt;
    // the paint gate compares Time segments None / 4 bars with one build); the user's choice (ui-options.txt) wins as before
    if (const auto* v = std::getenv ("LYNX_PR_TIME_SEGMENTS"); v != nullptr && v[0] >= '0' && v[0] <= '4' && v[1] == 0)
        return v[0] - '0';
    return 3; // FL 2026's default, 4 bars (owner decision G2 B: the paint gate passed with it, worst +0.71 %)
}

bool PianoRollComponent::liveNotes() const { return fitKeysToNotes && ! liveNoteColour.isTransparent() && theme::livelook::active(); }

void PianoRollComponent::paint (juce::Graphics& g)
{
    const uitrace::Scope trace ("PianoRollComponent paint", true, g.getClipBounds());
    const juce::ScopedValueSetter<int> laneOnce (paintLaneBoxId, laneBox.getSelectedId()); // (round 190sz: laneId() for this paint)
    const auto& song = engine.getSong();
    const auto& pattern = currentPattern (song);
    const auto channel = engine.getSelectedChannel();
    const auto grid = gridArea();
    const auto patternLength = pattern.effectiveLength (song.meter());
    const auto bar = song.barTicks();
    updateAutoKey(); // (round 190jv: View › Scale highlighting › Automatic)

    // the overview follows the notes (edits, undo, another channel or pattern) and the view
    {
        // (round 190gp: hashed again only when the song, the pattern or the channel changed since the last paint;
        // LYNX_PAINT_SAVINGS=0 hashes on every paint, as before)
        const auto stamp = engine.getSongStamp();
        if (! ui::paintSavings() || stamp != overviewStamp || song.currentPattern != overviewPattern || channel != overviewChannel)
        {
            overviewStamp = stamp;
            overviewPattern = song.currentPattern;
            overviewChannel = channel;
            auto signature = (std::size_t) song.currentPattern * 1000003u + (std::size_t) channel * 7919u + pattern.notes.size();
            for (const auto& n : pattern.notes)
                signature = signature * 31u + (std::size_t) (n.start * 131 + n.length * 7 + n.key + n.channel * 257 + (n.muted ? 1 : 0));
            if (signature != overviewSignature)
            {
                overviewSignature = signature;
                overview.repaint();
            }
        }
        overview.setRange ((double) viewLengthTicks(), scrollTicks, grid.getWidth() / pixelsPerTick);
    }

    using namespace theme::colour;
    g.fillAll (bg1);
    g.setColour (bg3);
    g.fillRect (0, 0, getWidth(), toolbarHeight);
    g.setColour (border);
    g.fillRect (0, toolbarHeight - 1, getWidth(), 1);

    // round 190jo (design190ia FM-18): the grid a step clearer (rows 1.07:1 and beat lines 1.15:1 before; FL's and Live's
    // users ask for a readable grid), derived from the theme's tokens so a theme still applies; the Playlist keeps its own
    const auto lift = [] (juce::Colour c, float amount) { return c.interpolatedWith (textPrimary, amount); };
    // round 190zx: FL's View › Grid contrast / Invert grid (measured on FL 2026: row 52, lines Medium -10 / -18 / -36, Low
    // half that, High twice; Invert grid off flips the lines to the other side of the row). Round 190zz (owner, 190zx
    // decision G1 b): as in FL, Invert grid ticked (the default) draws the lines DARKER than the rows (0.8 x so the bar
    // lines do not all clip to black on LYNX's dark rows); unticked = LYNX's earlier look, lines lighter than the rows,
    // bit for bit at Medium
    const auto gridMix = [] (juce::Colour line) {
        if (gridContrast == 1 && ! invertGrid)
            return line;
        const auto row = rowWhite;
        const auto k = (gridContrast == 0 ? 0.5f : gridContrast == 2 ? 2.0f : 1.0f) * (invertGrid ? -0.8f : 1.0f);
        const auto mix = [k] (juce::uint8 r, juce::uint8 l) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt ((float) r + k * ((float) l - (float) r))); };
        return juce::Colour (mix (row.getRed(), line.getRed()), mix (row.getGreen(), line.getGreen()), mix (row.getBlue(), line.getBlue()));
    };
    const auto prBar = gridMix (lift (gridBar, 0.06f)), prBeat = gridMix (lift (gridBeat, 0.05f)), prStep = gridMix (lift (gridStep, 0.035f));
    const auto prRowBlack = rowBlack.interpolatedWith (juce::Colours::black, 0.1f);
    // rollup 0.1.31 step 3 (owner: key regions looked much fainter than FL's, pair-01 of round 190nu): a row in the scale
    // (key regions, a chosen scale, Automatic) is the white-key row lifted above the 1 px row line, as FL's in-scale rows
    // are (FL 2026: row 1.18 x its line in luma, out-of-scale rows below the in-scale ones); here 0.07 to textPrimary takes
    // rowWhite from 1.27:1 under the line to 1.18:1 over it, and the out-of-scale rows keep the black-key shade
    const auto prRowIn = rowWhite.interpolatedWith (textPrimary, 0.07f);
    // issue #205 (round 190lw): a selected note's row band (FL 2026 capture: BANDNOTE)
    const auto rowBand = [] (juce::Colour row, bool live) { return row.interpolatedWith (textPrimary, live ? 0.10f : 0.10f); };

    // round 190zy-C (owner decision G2 B): View › Time segments' shade drawn in the grid's own solid fills (see the grid
    // below); set there: whether it is, and the lines' shaded colours
    auto solidShade = false;
    juce::Colour prBarShaded, prBeatShaded, prStepShaded;

    auto drawVerticalGrid = [&] (juce::Rectangle<int> area, bool shaded = false) {
        // grid lines: bar > beat > snap (unless too dense)
        // (issue #504, round 193d: the beats of the time signature, each signature's lines from its own start; beats closer
        // than a quarter note's go when they are too dense too)
        const auto stepOf = [this] (const metergrid::Section& s) {
            const auto step = gridTicksIn (s);
            if ((double) step * pixelsPerTick >= 6.0)
                return step;
            return s.beat() >= ppq || (double) s.beat() * pixelsPerTick >= 6.0 ? s.beat() : s.bar();
        };
        std::size_t span = 0; // (the lines go left to right, as the shaded spans)

        metergrid::forEachLine (pattern.markers, song.meter(), (std::int64_t) std::floor (scrollTicks), (std::int64_t) std::ceil (xToTick (area.getRight())), stepOf,
                                [&] (std::int64_t tick, int kind) {
            const auto x = (float) tickToX ((double) tick);
            auto inShade = false;
            if (shaded && solidShade)
            {
                while (span < shadeSpans.size() && shadeSpans[span].c1 <= (int) x)
                    ++span;
                inShade = span < shadeSpans.size() && shadeSpans[span].c0 <= (int) x;
            }
            if (inShade)
                g.setColour (kind == 0 ? prBarShaded : kind == 1 ? prBeatShaded : prStepShaded);
            else
                g.setColour (kind == 0 ? prBar : kind == 1 ? prBeat : prStep);
            g.drawVerticalLine ((int) x, (float) area.getY(), (float) area.getBottom());
        });
    };

    // round 190ge: what this paint may change. A moving playhead repaints a 14-pixel column many times a second, and
    // every note drawn outside it (a rounded rectangle is a path to build and fill) was work for no pixel: the notes,
    // ghosts and velocity markers whose drawing lies wholly outside are skipped (the pixels stay the same)
    const auto dirtyArea = g.getClipBounds();
    const auto cull = ui::paintSavings(); // (LYNX_PAINT_SAVINGS=0: everything drawn, as before)
    const auto outside = [&dirtyArea, cull] (const juce::Rectangle<float>& r, float margin) {
        return cull && ! r.expanded (margin).getSmallestIntegerContainer().intersects (dirtyArea);
    };

    const auto liveLookNotes = liveNotes(); // (round 190jn: docked in the Clip View's Live look)

    // --- grid ------------------------------------------------------------
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (grid);

        // round 190zx (FL's View › Time segments, FL 2026 capture raw/fl-pr-ts-*.png): every other segment about 6 levels
        // darker over the rows and their lines (FL: 52 -> 46; LYNX's darker rows 28 -> 22); 4 bars by default; Markers: between the pattern's
        // time markers (FL shades the whole roll while there are none). The segments in view, left to right.
        // Round 190zy-C (owner decision G2 B): that shade was a translucent black over the whole grid height per segment,
        // a blending pass over half the grid (+32 % of Live's Patience piano roll frame with 4 bars). Now the columns a
        // segment covers wholly get the rows, the lines and the empty grid in their shaded colours (the same blend of each
        // opaque colour, worked out once: the same pixels), and only a segment's two edge columns, which it may cover in
        // part, are blended as before. LYNX_PAINT_SAVINGS=0, a scaled or GPU context, a translucent theme colour: as before.
        const auto shadeOn = timeSegments > 0 && ! liveLookNotes;
        const auto segmentShade = juce::Colours::black.withAlpha (0.2f);
        shadeSpans.clear();
        if (shadeOn)
        {
            const auto fromTick = (std::int64_t) std::floor (xToTick (grid.getX())), toTick = (std::int64_t) std::ceil (xToTick (grid.getRight()));
            const auto add = [&] (std::int64_t a, std::int64_t b) {
                const auto x0 = std::max ((float) grid.getX(), (float) tickToX ((double) a)), x1 = std::min ((float) grid.getRight(), (float) tickToX ((double) b));
                if (x1 > x0)
                {
                    const juce::Rectangle<float> r (x0, (float) grid.getY(), x1 - x0, (float) grid.getHeight());
                    // the columns it covers wholly: past the column of its left edge, before the column of its right edge
                    shadeSpans.push_back ({ r, (int) std::floor (r.getX()) + 1, (int) std::floor (r.getRight()) });
                }
            };
            if (timeSegments == 4)
            {
                // (the markers in tick order without a container: the next one after `from` each time; a pattern has few)
                std::int64_t from = std::min<std::int64_t> (fromTick, 0) - 1;
                for (int i = 0; from <= toTick; ++i)
                {
                    auto to = std::numeric_limits<std::int64_t>::max();
                    for (const auto& m : pattern.markers)
                        if (m.tick > from && m.tick < to)
                            to = m.tick;
                    const auto end = to == std::numeric_limits<std::int64_t>::max() ? std::max (toTick, from) + 1 : to;
                    if (i % 2 == 0)
                        add (from, end);
                    from = end;
                }
            }
            else
            {
                // (issue #504: beats and bars of the signature in force, started again where it changes)
                metergrid::forEachDarkSegment (pattern.markers, song.meter(), fromTick, toTick,
                                               [] (const metergrid::Section& s) { return timeSegments == 1 ? s.beat() : timeSegments == 2 ? s.bar() : s.bar() * 4; }, add);
            }
        }
        const auto shadePixel = segmentShade.getPixelARGB();
        // an opaque colour as the shade's blend leaves it (JUCE's software renderer: PixelARGB::blend, what the fill did)
        const auto shaded = [shadePixel] (juce::Colour c) {
            auto p = c.getPixelARGB();
            p.blend (shadePixel);
            return juce::Colour (p);
        };
        // (the CPU renderer at one pixel per unit only: there the blend's result is known to the bit and every fill covers whole
        // pixels. Scaled, a fill's edges are anti-aliased and the pieces would seam; Direct2D / CoreGraphics blend on their own)
        auto& context = g.getInternalContext();
        solidShade = ! shadeSpans.empty() && ui::paintSavings() && dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&context) != nullptr
                     && context.getPhysicalPixelScaleFactor() == 1.0f && bg1.isOpaque() && rowWhite.isOpaque() && rowBlack.isOpaque()
                     && textPrimary.isOpaque() && prBar.isOpaque() && prBeat.isOpaque() && prStep.isOpaque();
        if (solidShade)
        {
            prBarShaded = shaded (prBar);
            prBeatShaded = shaded (prBeat);
            prStepShaded = shaded (prStep);
        }
        // [x0, x1) x [y, y + h) in `c` (opaque), the wholly shaded columns in its shaded colour
        // (only the part inside what this paint may change: a playhead column repaint is 14 px wide)
        const auto clipLeft = dirtyArea.getX(), clipRight = dirtyArea.getRight();
        const auto fillRun = [&] (juce::Colour c, int x0, int x1, int y, int h) {
            x0 = std::max (x0, clipLeft);
            x1 = std::min (x1, clipRight);
            if (x1 <= x0)
                return;
            auto x = x0;
            auto dark = c;
            auto darkMade = false;
            for (const auto& s : shadeSpans)
            {
                if (s.c1 <= x || s.c0 >= s.c1)
                    continue;
                if (s.c0 >= x1)
                    break;
                const auto a = std::max (s.c0, x), b = std::min (s.c1, x1);
                if (a > x)
                {
                    g.setColour (c);
                    g.fillRect (x, y, a - x, h);
                }
                if (! darkMade)
                {
                    dark = shaded (c);
                    darkMade = true;
                }
                g.setColour (dark);
                g.fillRect (a, y, b - a, h);
                x = b;
            }
            if (x1 > x)
            {
                g.setColour (c);
                g.fillRect (x, y, x1 - x, h);
            }
        };
        // the rows' vertical runs (the grid outside them shows bg1, shaded as well)
        shadeRowRuns.clear();

        const auto autoRows = isAutoScale();
        const auto chosenScale = scaleIndex() > 0; // (round 190kd: read once per paint, not per row)
        // issue #205 (round 190lw): FL's row bands — the rows of the selected notes lit across the whole grid, and while a
        // note is pressed or dragged, the rows of the notes that follow the mouse (the hover band no longer goes away)
        const auto noteDrag = drag == Drag::move || drag == Drag::resize || drag == Drag::resizeLeft;
        auto bandRows = rowbands::of (pattern.notes, selection);
        if (noteDrag)
            bandRows |= rowbands::of (pattern.notes, dragIndices);
        // round 190nu (core/KeyRegions.h): FL's key markers shade each region's rows for its own key (before the first one,
        // and after a Default one, the editor's own scale as before); only the regions in view, none without key markers
        struct RegionRows
        {
            int x0, x1;
            keyregions::State state;
            keyregions::Degrees degrees;
        };
        std::vector<RegionRows> regionRows;
        // round 190pf (P13): the Chord lane's chord at the song position lights its notes' rows (the scale's shade, the
        // rows out of the chord the black-key shade); it wins over the scale and the key regions while it shows
        const auto chordRows = gridHighlights && ! liveLookNotes && shownChord.root >= 0;
        if (gridHighlights && ! liveLookNotes && ! chordRows && keyregions::hasKeyMarkers (pattern))
        {
            const auto rightTick = (std::int64_t) xToTick (grid.getRight()) + 1;
            for (const auto& span : keyregions::spans (pattern, std::max<std::int64_t> (rightTick, 1)))
            {
                auto x0 = (int) std::floor (tickToX ((double) span.from)), x1 = (int) std::ceil (tickToX ((double) span.to));
                x0 = std::max (x0, grid.getX());
                x1 = std::min (x1, grid.getRight());
                if (x1 > x0)
                    regionRows.push_back ({ x0, x1, span.state, span.state.kind == keyregions::State::key ? keyregions::degreesOf (span.state.value) : keyregions::Degrees {} });
            }
            if (! regionRows.empty()) // (the last region goes on past the right edge)
                regionRows.back().x1 = grid.getRight();
        }
        for (int key = 0; key < 128; ++key)
        {
            const auto y = keyToY (key);

            if (! rows.shown (key) || y > grid.getBottom() || y + rowHeight < grid.getY())
                continue;

            // Note grid highlights (Alt+B, round 168g): off, every row looks the same (FL's "BlackKeys" option)
            auto row = gridHighlights && blackKeyRows && isBlackKey (key) ? prRowBlack : rowWhite; // (FL's Default: none, #212)
            if (gridHighlights && autoRows) // FL's Automatic (round 190jv): the rows out of the guessed key dark; no guess, none
                row = autoKey < 0 ? rowWhite : scaledetect::inScale (autoKey, key) ? prRowIn : prRowBlack;
            else if (gridHighlights && chosenScale)
                // a chosen scale as FL shades it (round 190kd, owner's decision; FL 2026 shot: the rows out of the scale
                // take the black-key shade, the rows in it the white-key one, black keys or not; rollup step 6: 190jo's
                // black-key shade `prRowBlack`, as step 5 did for Automatic)
                row = inScale (key) ? prRowIn : prRowBlack;
            if (chordRows)
                row = (shownChord.mask & (1 << (key % 12))) != 0 ? prRowIn : prRowBlack;
            if (liveLookNotes) // (round 190jn: Live's note editor, one grey with a darker line under each row)
                row = juce::Colour (0xff464f53);
            if (bandRows.test ((std::size_t) key))
                row = rowBand (row, liveLookNotes);
            else if (key == hover.key && drag == Drag::none)
                row = row.interpolatedWith (textPrimary, 0.04f); // the row under the mouse
            if (solidShade)
            {
                if (! shadeRowRuns.empty() && shadeRowRuns.back().first == y + rowHeight)
                    shadeRowRuns.back().first = y; // (the next key's row lies right above: one run)
                else
                    shadeRowRuns.push_back ({ y, y + rowHeight });
            }
            if (regionRows.empty())
            {
                if (solidShade)
                    fillRun (row, grid.getX(), grid.getRight(), y, rowHeight);
                else
                {
                    g.setColour (row);
                    g.fillRect (grid.getX(), y, grid.getWidth(), rowHeight);
                }
            }
            else
                for (const auto& r : regionRows)
                {
                    auto shade = row; // (the editor's own scale)
                    if (r.state.kind != keyregions::State::editor)
                    {
                        shade = r.state.kind == keyregions::State::key ? (r.degrees.contains (key) ? prRowIn : prRowBlack)
                                                                       : (blackKeyRows && isBlackKey (key) ? prRowBlack : rowWhite);
                        if (bandRows.test ((std::size_t) key))
                            shade = rowBand (shade, false);
                        else if (key == hover.key && drag == Drag::none)
                            shade = shade.interpolatedWith (textPrimary, 0.04f);
                    }
                    if (solidShade)
                        fillRun (shade, r.x0, r.x1, y, rowHeight);
                    else
                    {
                        g.setColour (shade);
                        g.fillRect (r.x0, y, r.x1 - r.x0, rowHeight);
                    }
                }
            // (round 190jn: Live's darker line under each row; round 190jo FM-15: FL's 1 px line under every row, the note
            // sits above it)
            if (liveLookNotes || rowHeight >= 10)
            {
                if (solidShade) // (the Live look never shades)
                    fillRun (prStep, grid.getX(), grid.getRight(), y + rowHeight - 1, 1);
                else
                {
                    g.setColour (liveLookNotes ? juce::Colour (0xff3d4548) : prStep);
                    g.drawHorizontalLine (y + rowHeight - 1, (float) grid.getX(), (float) grid.getRight());
                }
            }

            if (! padRows.empty() || key % 12 == (folded() ? scaleRoot() : 0)) // folded: the octave line under each root (pads: each row)
            {
                if (solidShade)
                    fillRun (prBeat, grid.getX(), grid.getRight(), y + rowHeight - 1, 1);
                else
                {
                    g.setColour (prBeat);
                    g.drawHorizontalLine (y + rowHeight - 1, (float) grid.getX(), (float) grid.getRight());
                }
            }
        }
        if (solidShade)
        {
            // the grid outside the rows shows bg1 (the frame's first fill): shaded there too
            std::sort (shadeRowRuns.begin(), shadeRowRuns.end());
            auto top = grid.getY();
            for (const auto& [from, to] : shadeRowRuns)
            {
                if (from > top)
                    fillRun (bg1, grid.getX(), grid.getRight(), top, std::min (from, grid.getBottom()) - top);
                top = std::max (top, to);
            }
            if (grid.getBottom() > top)
                fillRun (bg1, grid.getX(), grid.getRight(), top, grid.getBottom() - top);
        }

        drawVerticalGrid (grid, true);
        // the Time segments' shade (see above): the edge columns of each segment, or the whole of it the way it was drawn
        if (! shadeSpans.empty())
        {
            g.setColour (segmentShade);
            for (const auto& s : shadeSpans)
            {
                if (! solidShade)
                {
                    g.fillRect (s.rect);
                    continue;
                }
                for (const auto column : { s.c0 - 1, s.c1 })
                {
                    if ((column == s.c1 && s.c1 == s.c0 - 1) || column < clipLeft || column >= clipRight)
                        continue; // (a segment inside one column: done once; a column this paint does not change)
                    const juce::Graphics::ScopedSaveState edge (g);
                    g.reduceClipRegion (column, grid.getY(), 1, grid.getHeight());
                    g.fillRect (s.rect);
                }
            }
        }
        paintBackgroundWave (g, grid);

        // the time selection (Ctrl+drag on the ruler): Insert / Delete space, Trim
        if (timeFrom >= 0 && timeTo > timeFrom)
        {
            g.setColour (selectionFill.withMultipliedAlpha (0.45f));
            g.fillRect (juce::Rectangle<float> ((float) tickToX ((double) timeFrom), (float) grid.getY(),
                                                (float) ((double) (timeTo - timeFrom) * pixelsPerTick), (float) grid.getHeight()));
        }

        // outside the pattern is darkened
        const auto endX = (float) tickToX ((double) patternLength);
        g.setColour (bg0.withAlpha (0.55f));
        g.fillRect (juce::Rectangle<float> (endX, (float) grid.getY(), (float) grid.getRight() - endX, (float) grid.getHeight()));

        // ghost notes (Alt+V). This channel's notes in the other clips that play at the same time in the
        // Playlist: hollow outlines. The other channels of this pattern: solid grey (a bit brighter, with
        // their channel colour on the edge, when Ctrl+Alt+V makes them editable)
        if (showGhosts)
        {
            for (const auto& n : polish::clipGhostNotes (song, song.currentPattern, channel))
            {
                if (! rows.shown (n.key))
                    continue;
                const auto r = noteRect (n);
                if (r.getRight() < (float) grid.getX() || r.getX() > (float) grid.getRight() || outside (r, 2.0f))
                    continue;
                g.setColour (textPrimary.withAlpha (0.30f));
                g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
            }
        }

        // round 190rc (Discord 11-24, sidthenugget): in Track-only mode and the Simple layout a clip holds one instrument,
        // so the ghosts are the other tracks' notes playing at the same time (drawn as FL's ghosts; not editable)
        if (showGhosts && (trackonly::active() || layoutstyle::current() == layoutstyle::Style::simple))
            for (const auto& n : polish::clipGhostNotes (song, song.currentPattern, channel, 2000, true))
            {
                if (! ghostShown (n.channel) || ! rows.shown (n.key))
                    continue;
                const auto r = noteRect (n);
                if (r.getRight() < (float) grid.getX() || r.getX() > (float) grid.getRight() || outside (r, 2.0f))
                    continue;
                g.setColour (textPrimary.withAlpha (0.14f));
                g.fillRoundedRectangle (r, 2.0f);
                g.setColour (textPrimary.withAlpha (0.22f));
                g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
            }

        for (const auto& n : pattern.notes)
        {
            if (edits (n) || ! showGhosts || ! ghostShown (n.channel) || ! rows.shown (n.key))
                continue;

            const auto r = noteRect (n);
            if (outside (r, 2.0f))
                continue;
            const auto hovered = &n - pattern.notes.data() == hover.ghost;
            // (round 190jo FM-20: FL's ghosts are full-row bars, 1.48:1 over the field with a 1 px edge, no label: the
            // light text at 14 % with a 22 % edge reads the same on LYNX's dark rows)
            g.setColour (textPrimary.withAlpha (hovered ? 0.20f : editGhosts ? 0.17f : 0.14f));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (textPrimary.withAlpha (hovered ? 0.40f : editGhosts ? 0.30f : 0.22f));
            g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);

            if (editGhosts && n.channel >= 0 && n.channel < (int) song.channels.size() && song.channels[(std::size_t) n.channel].colour != 0)
            {
                g.setColour (theme::tame (juce::Colour (song.channels[(std::size_t) n.channel].colour)).withAlpha (0.7f));
                g.fillRect (r.withWidth (2.0f).reduced (0.0f, 1.0f));
            }
        }

        for (int i = 0; i < (int) pattern.notes.size(); ++i)
        {
            const auto& n = pattern.notes[(std::size_t) i];

            if (! edits (n) || ! rows.shown (n.key))
                continue;

            const auto r = noteRect (n);
            if (outside (r, 2.0f)) // (its outline, grips, marks and label all lie inside r)
                continue;
            const auto selected = isSelected (i);
            const auto hovered = i == hover.note && drag == Drag::none;
            // a selected muted note keeps a muted look (round 167k: Alt+M on a selection showed no change)
            auto fill = selected ? theme::selectedNoteColour (n.muted) // (round 190wt: apart from the notes' red; FL-PROOF Q4)
                                 : n.muted ? noteMuted : theme::noteGroupColour (n.colour, n.velocity);
            if (liveLookNotes && ! selected && ! n.muted) // Live: the clip's colour × 0.86 with a black edge, square
            {
                fill = theme::liveShade (liveNoteColour, 0.86f).withAlpha (1.0f);
                if (hovered)
                    fill = fill.brighter (0.18f);
                g.setColour (fill);
                g.fillRect (r);
                g.setColour (juce::Colours::black);
                g.drawRect (r, 1.0f);
            }
            else
            {
                if (hovered)
                    fill = fill.brighter (0.18f);
                // (round 190wt: a selected note is its colour alone, as FL's, its own edge; the hovered one keeps the light outline)
                paintNoteBody (g, r, fill, hovered && ! selected ? textPrimary.withAlpha (0.75f) : juce::Colour(), nolength::is (n) ? 3.0f : 2.0f);
            }
            if (nolength::is (n)) // FL's pill (issue #272, round 190tc: every note of no length): the body alone
                continue;

            // "All" channels: whose note it is, by the channel's colour on its left edge (issue #12)
            if (allChannels && n.channel >= 0 && n.channel < (int) song.channels.size() && r.getWidth() > 5.0f)
            {
                const auto c = song.channels[(std::size_t) n.channel].colour;
                g.setColour ((c != 0 ? theme::tame (juce::Colour (c)) : textPrimary.withAlpha (0.5f)).withAlpha (0.9f));
                g.fillRect (r.withWidth (2.5f).reduced (0.0f, 1.5f).translated (1.0f, 0.0f));
            }

            // the edge under the mouse shows its grip
            if (hovered && (hover.zone == gesture::Zone::rightEdge || hover.zone == gesture::Zone::leftEdge))
            {
                const auto gripX = hover.zone == gesture::Zone::rightEdge ? r.getRight() - 3.0f : r.getX() + 1.0f;
                g.setColour (textPrimary);
                g.fillRoundedRectangle (gripX, r.getY() + 2.0f, 2.0f, juce::jmax (2.0f, r.getHeight() - 4.0f), 1.0f);
            }

            if (n.group != 0 && r.getWidth() > 10.0f) // grouped: a small link mark at the top right
            {
                g.setColour (bg0.withAlpha (0.7f));
                g.fillEllipse (r.getRight() - 6.0f, r.getY() + 1.5f, 3.5f, 3.5f);
            }

            // round 190pm (P19): ratchets as thin dividers where each strike starts, a Condition as a small bar along the bottom
            // edge (LYNX's own marks, clear of the label; drawn only on notes that have them)
            if (n.hasRatchets() && n.repeat == 0 && r.getWidth() > 8.0f && r.getHeight() > 4.0f)
            {
                const auto strikes = noterepeat::ratchetCount (n);
                g.setColour (bg0.withAlpha (0.55f));
                for (int k = 1; k < strikes; ++k)
                {
                    const auto x = r.getX() + r.getWidth() * (float) k / (float) strikes;
                    if (x - r.getX() >= 2.0f)
                        g.fillRect (juce::Rectangle<float> (x - 0.5f, r.getY() + 2.0f, 1.0f, r.getHeight() - 4.0f));
                }
            }
            if (n.hasCondition() && r.getWidth() > 12.0f && r.getHeight() > 6.0f)
            {
                g.setColour (bg0.withAlpha (0.7f));
                g.fillRect (juce::Rectangle<float> (r.getX() + 3.0f, r.getBottom() - 3.0f, juce::jmin (8.0f, r.getWidth() - 6.0f), 1.5f));
            }

            // a Chance below 100 % (round 187c): a small triangle in the top-left corner, as Live 12 marks it ("A small
            // triangle is displayed in the upper-left corner of notes with probability values less than 100%")
            if ((n.chance < 1.0f || n.chanceGroup != 0) && r.getWidth() > 6.0f && r.getHeight() > 5.0f)
            {
                juce::Path corner;
                const auto size = juce::jmin (6.0f, r.getHeight() - 2.0f);
                corner.addTriangle (r.getX() + 1.0f, r.getY() + 1.0f, r.getX() + 1.0f + size, r.getY() + 1.0f, r.getX() + 1.0f, r.getY() + 1.0f + size);
                g.setColour (bg0.withAlpha (0.75f));
                g.fillPath (corner);
            }

            if (n.porta) // porta (round 190oa, DE-81, capture 190oa fl-pr-porta-mark: FL's "/" ~10 × 7 px near the note's right
            {            // end, 3 px in, centred, in the note's label colour)
                const auto w = juce::jmin (10.0f, juce::jmax (3.0f, r.getWidth() - 6.0f)), h = juce::jmin (7.0f, r.getHeight() - 4.0f);
                const auto x1 = r.getRight() - 3.0f, cy = r.getCentreY();
                g.setColour (bg0.withAlpha (0.65f));
                g.drawLine (x1 - w, cy + h * 0.5f, x1, cy - h * 0.5f, 2.0f);
            }

            if (n.slide) // slide mark: FL's manual (Piano roll): "slide notes have a small triangle on the right" (round 190kn, DE-80)
            {
                // issue #272 (round 190qo, FL 2026 capture shots/fl/272-fl-slide-mark-x8.png): FL's mark is a small right
                // triangle, its right angle at the bottom right (◢), 7 x 7 px on a 15 px note, centred in the note's
                // height, its right side 2 px in from the note's right edge. LYNX drew a ▶ wedge over the note's whole
                // height, which looked like a differently shaped note.
                const auto size = juce::jmin (7.0f, r.getHeight() - 4.0f, juce::jmax (3.0f, r.getWidth() - 4.0f));
                if (size >= 2.0f)
                {
                    const auto right = r.getRight() - 2.0f, bottom = r.getCentreY() + size * 0.5f;
                    juce::Path mark;
                    mark.addTriangle (right - size, bottom, right, bottom, right, bottom - size);
                    g.setColour (bg0.withAlpha (0.65f));
                    g.fillPath (mark);
                }
            }

            if (gesture::noteLabelFits (r.getWidth(), rowHeight)) // the note's name, readable on its colour
            {
                // (round 190jo FM-16: a dark label on a light note, as FL's: bg0 on LYNX red is 5.3:1, the light label was
                // 2.3:1; bold, 3 px in from the left as FL's)
                g.setColour (noteLabelColour (fill));
                g.setFont (noteLabelFont (rowHeight));
                textcache::drawText (g, keyName (n.key), r.withTrimmedLeft (n.porta ? 11.0f : 3.0f).withTrimmedRight (n.slide ? 11.0f : 3.0f), juce::Justification::centredLeft, true);
            }
        }

        // round 177d: the notes being played into a take grow with the playhead until they are released (then the
        // recorded note takes their place); FL 2026 draws them so, as ordinary notes (REA_rodada177d §1.3, g03)
        if (engine.isLiveRecording())
            for (const auto& n : engine.liveRecording().held)
            {
                if (! edits (n) || ! rows.shown (n.key))
                    continue;
                const auto r = noteRect (n);
                const auto fill = theme::noteGroupColour (n.colour, n.velocity);
                paintNoteBody (g, r, fill, {});
                if (gesture::noteLabelFits (r.getWidth(), rowHeight))
                {
                    g.setColour (noteLabelColour (fill));
                    g.setFont (noteLabelFont (rowHeight));
                    textcache::drawText (g, keyName (n.key), r.reduced (3.0f, 0.0f), juce::Justification::centredLeft, true);
                }
            }

        // the selection's stretch handle: a tab at its right end with two grips
        if (const auto handle = stretchHandle(); ! handle.isEmpty() && (drag == Drag::none || drag == Drag::stretch))
        {
            const auto lit = hover.stretch || drag == Drag::stretch;
            g.setColour (lit ? accentHover : accent.withAlpha (theme::alpha::strong));
            g.fillRoundedRectangle (handle, 3.0f);
            g.setColour (onAccent.withAlpha (0.9f));
            g.fillRect (handle.getCentreX() - 2.0f, handle.getY() + 5.0f, 1.0f, handle.getHeight() - 10.0f);
            g.fillRect (handle.getCentreX() + 1.0f, handle.getY() + 5.0f, 1.0f, handle.getHeight() - 10.0f);

            if (lit) // the stretched span, from the anchor to the handle
            {
                g.setColour (accent.withAlpha (theme::alpha::line));
                const auto x0 = (float) tickToX ((double) (drag == Drag::stretch ? stretchAnchor : 0));
                if (drag == Drag::stretch)
                    g.drawVerticalLine ((int) x0, (float) grid.getY(), (float) grid.getBottom());
                g.drawVerticalLine ((int) handle.getX() - 2, (float) grid.getY(), (float) grid.getBottom());
            }
        }

        if (! mpeLaneAreas().empty()) // (round 190hy: as Live's MPE view, each note's pitch curve over it)
            paintMpePitchOnNotes (g, grid);

        // round 190nu: the Scale degree chord a click would write, as outlines with its numeral and name (LYNX's look: the
        // accent outline, a faint fill; only while the degree stamp is chosen and the mouse rests on the empty grid)
        if (degreeGhost.tick >= 0 && ! degreeGhost.keys.empty())
        {
            const auto x = (float) tickToX ((double) degreeGhost.tick);
            const auto w = juce::jmax (6.0f, (float) ((double) degreeGhost.length * pixelsPerTick) - 1.0f);
            float top = (float) grid.getBottom(), bottom = (float) grid.getY();
            for (const auto k : degreeGhost.keys)
                if (rows.shown (k))
                {
                    const auto r = juce::Rectangle<float> (x, (float) keyToY (k) + 1.0f, w, (float) rowHeight - 2.0f);
                    g.setColour (accent.withAlpha (theme::alpha::wash));
                    g.fillRoundedRectangle (r, 2.0f);
                    g.setColour (accent.withAlpha (theme::alpha::strong));
                    g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
                    top = juce::jmin (top, r.getY());
                    bottom = juce::jmax (bottom, r.getBottom());
                }
            if (top - 20.0f < (float) grid.getY()) // (no room above the chord: the label goes under it)
                top = bottom + 20.0f;
            if (degreeGhost.label.isNotEmpty())
            {
                g.setFont (theme::font (theme::type::caption, true));
                const auto tw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), degreeGhost.label) + 10;
                const auto tag = juce::Rectangle<float> (x, top - 18.0f, (float) tw, 16.0f);
                g.setColour (bg4.withAlpha (0.94f));
                g.fillRoundedRectangle (tag, 3.0f);
                g.setColour (accent.withAlpha (theme::alpha::strong));
                g.drawRoundedRectangle (tag.reduced (0.5f), 3.0f, 1.0f);
                g.setColour (textPrimary);
                g.drawText (degreeGhost.label, tag.toNearestInt(), juce::Justification::centred, false);
            }
        }

        if (! rubberBand.isEmpty())
        {
            g.setColour (selectionFill);
            g.fillRect (rubberBand);
            g.setColour (theme::colour::selection);
            g.drawRect (rubberBand);
        }

        if (drag == Drag::knife)
        {
            juce::Path cut;
            cut.startNewSubPath (knifeFrom.toFloat());
            cut.lineTo (knifeTo.toFloat());
            juce::Path dashed;
            const float dash[] = { 5.0f, 3.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (dashed, cut, dash, 2);
            g.setColour (textPrimary);
            g.fillPath (dashed);
        }

        if (playheadTick >= 0.0 && ! gpuPlayhead.isShowing()) // (round 190ip: the GPU moves it while playing)
        {
            g.setColour (playhead);
            g.drawVerticalLine ((int) tickToX (playheadTick), (float) grid.getY(), (float) grid.getBottom());
        }
    }

    // --- velocity lane -----------------------------------------------------
    // (round 190on, P10: once for each stacked lane, top to bottom, then the bottom lane; with none, once as before)
    for (int laneIndex = 0; laneIndex <= (int) stacked.size(); ++laneIndex)
    {
        const LaneScope laneScope (*this, laneIndex < (int) stacked.size() ? laneIndex : -1);
        {
            const auto lane = velocityArea();
            g.setColour (rowWhite); // (round 190jo FM-19: FL's lane is the roll's field with its beat lines, not a darker well)
            g.fillRect (lane);
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (lane);
            drawVerticalGrid (lane);
            // the time selection goes on through the lanes, behind their values, as in FL (round 192e). Clip-launch: as before
            if (timeFrom >= 0 && timeTo > timeFrom && layoutstyle::current() != layoutstyle::Style::clipLaunch)
            {
                g.setColour (selectionFill.withMultipliedAlpha (0.45f));
                g.fillRect (juce::Rectangle<float> ((float) tickToX ((double) timeFrom), (float) lane.getY(),
                                                    (float) ((double) (timeTo - timeFrom) * pixelsPerTick), (float) lane.getHeight()));
            }
            g.setColour (border);
            g.drawHorizontalLine (lane.getY(), (float) lane.getX(), (float) lane.getRight());

            const auto usable = (float) lane.getHeight() - 8.0f;
            const auto bipolar = laneIsBipolar();
            const auto base = bipolar ? (float) lane.getBottom() - 2.0f - usable * 0.5f : (float) lane.getBottom();

            if (bipolar)
            {
                g.setColour (textPrimary.withAlpha (0.15f));
                g.drawHorizontalLine ((int) base, (float) lane.getX(), (float) lane.getRight());
            }

            if (const auto target = eventLaneTarget()) // pattern events: held values, a dot on each event
            {
                const auto* events = eventedit::findLane (pattern, *target);
                if (events != nullptr && ! events->events.empty())
                {
                    juce::Path held;
                    const auto yOf = [&] (float v) { return (float) lane.getBottom() - 2.0f - usable * v; };
                    auto x = (float) tickToX (0.0);
                    auto y = yOf (events->events.front().value);
                    held.startNewSubPath (x, y);
                    for (const auto& ev : events->events)
                    {
                        const auto ex = (float) tickToX ((double) ev.tick);
                        held.lineTo (ex, y);
                        y = yOf (ev.value);
                        held.lineTo (ex, y);
                    }
                    held.lineTo ((float) lane.getRight(), y);
                    g.setColour (accent.withAlpha (theme::alpha::strong));
                    g.strokePath (held, juce::PathStrokeType (1.5f));
                    for (const auto& ev : events->events)
                        g.fillEllipse ((float) tickToX ((double) ev.tick) - 2.5f, yOf (ev.value) - 2.5f, 5.0f, 5.0f);
                }
                else
                {
                    g.setColour (textDisabled);
                    g.setFont (theme::font (theme::type::small));
                    textcache::drawText (g, tr ("No events yet: draw them here"), lane.reduced (8, 4), juce::Justification::centredLeft, true);
                }
            }
            const auto clipShown = clipLaneIndex() >= 0;
            if (clipShown) // round 192c: an automation clip of the Playlist
                paintClipLane (g);
            const auto mpeLanes = mpeLaneAreas(); // (round 190hy: the notes' MPE curves instead of their stems)
            if (! mpeLanes.empty())
            {
                const auto range = drag == Drag::mpePoint || drag == Drag::mpeDraw ? mpeDragRange : mpePitchRange();
                for (const auto& [area, id] : mpeLanes)
                    if (isMpeLane (id))
                        paintMpeLane (g, area, id, range);
                    else
                        paintMpeValueLane (g, area, id); // (round 190jd: the MPE tab's Velocity / Release Velocity lanes)
            }
            else
            {
                // the lane's name in it, as FL writes it next to "Control" (round 149: the box on the left is narrow)
                g.setColour (theme::colour::textSecondary.withAlpha (0.8f));
                g.setFont (theme::font (theme::type::caption, true));
                // (round 190wt, audit W3: "Veloc..." in a narrow lane: the lane chooser beside it already names it, so a
                // name that doesn't fit is left out rather than cut)
                // (the chooser, as wide as its choice, may reach into the lane: it names the lane there itself)
                const auto nameBox = lane.reduced (8, 3).removeFromTop (14);
                const auto underChooser = laneBox.isVisible() && laneBox.getBounds().intersects (nameBox);
                if (clipShown) // (which clip, and which place of the Playlist: right of the chooser)
                    textcache::drawText (g, clipLaneTitle (clipLaneView()), underChooser ? nameBox.withLeft (juce::jmax (nameBox.getX(), laneBox.getRight() + 6)) : nameBox,
                                         juce::Justification::topLeft, true);
                else if (! underChooser && textcache::stringWidth (g.getCurrentFont(), laneName()) <= (float) nameBox.getWidth())
                    textcache::drawText (g, laneName(), nameBox, juce::Justification::topLeft, true);
            }

            // round 190mf (DL-80, capture 190mf B2): in the Clip View's Live look the hovered note's velocity marker and its
            // stem turn Live's blue (91,140,255); while a velocity is dragged the selected markers are Live's light cyan
            // (176,221,235), and the lane header shows the value at the marker's height (paint's lane label below)
            const auto liveVelocity = liveNotes() && laneId() == laneVelocity;
            liveVelocityReadout = {};
            for (int i = 0; i < (int) pattern.notes.size() && ! clipShown && ! eventLaneTarget() && mpeLanes.empty(); ++i)
            {
                const auto& n = pattern.notes[(std::size_t) i];

                if (! edits (n) || ! rows.shown (n.key))
                    continue;

                const auto x = (float) tickToX ((double) n.start);
                // (round 190ge: outside the repainted area — the marker's ±6 pixels, the Velocity Range box over the note's
                // length — nothing to draw; a probability group's line reaches another note, so those are always drawn)
                if (! (laneIsChance() && n.chanceGroup != 0)
                    && outside (juce::Rectangle<float> (x - 6.0f, (float) lane.getY(), 12.0f + juce::jmax (3.0f, (float) (n.length * pixelsPerTick)), (float) lane.getHeight()), 1.0f))
                    continue;
                const auto top = (float) lane.getBottom() - 2.0f - usable * laneValue (n);
                auto colour = isSelected (i) ? theme::selectedNoteColour() : theme::noteGroupColour (n.colour, n.velocity);
                if (n.muted)
                    colour = noteMuted;
                const auto hovered = i == hover.note && drag == Drag::none;
                if (liveVelocity && hovered)
                    colour = juce::Colour (91, 140, 255);
                else if (liveVelocity && drag == Drag::velocity && isSelected (i))
                    colour = juce::Colour (176, 221, 235);
                if (liveVelocity && ((hovered && lane.contains (lastMouse)) || (drag == Drag::velocity && isSelected (i) && liveVelocityReadout.note < 0)))
                    liveVelocityReadout = { i, top, juce::roundToInt (n.velocity * 127.0f) };
                // the velocity lane shows a note's Velocity Range (round 187c) as a shaded box over the note's length, from
                // its velocity to where the range reaches, as Live 12 draws it [LIVE 12.4 shot, live-02]
                if (laneId() == laneVelocity && n.velocityRange != 0.0f)
                {
                    const auto reach = juce::jlimit (1.0f / 127.0f, 1.0f, n.velocity + n.velocityRange);
                    const auto y2 = (float) lane.getBottom() - 2.0f - usable * reach;
                    const auto w = juce::jmax (3.0f, (float) (n.length * pixelsPerTick) - 1.0f);
                    g.setColour (colour.withAlpha (0.22f));
                    g.fillRect (juce::Rectangle<float> (x, juce::jmin (top, y2), w, std::abs (y2 - top)));
                    g.setColour (colour.withAlpha (0.5f));
                    g.drawHorizontalLine ((int) y2, x, x + w);
                }
                // a probability group (round 187c): its members' Chance markers joined by a line (the group has one Chance)
                if (laneIsChance() && n.chanceGroup != 0)
                    for (int j = i + 1; j < (int) pattern.notes.size(); ++j)
                        if (const auto& m = pattern.notes[(std::size_t) j]; m.chanceGroup == n.chanceGroup && edits (m) && rows.shown (m.key))
                        {
                            g.setColour (colour.withAlpha (0.5f));
                            const auto dash = std::array<float, 2> { 3.0f, 3.0f };
                            g.drawDashedLine (juce::Line<float> (x, top, (float) tickToX ((double) m.start), top), dash.data(), 2, n.chanceOne ? 1.0f : 2.0f);
                            break;
                        }
                g.setColour (hovered ? colour.brighter (0.3f) : colour.withAlpha (0.8f));
                g.fillRect (juce::Rectangle<float> (x, juce::jmin (top, base), hovered ? 3.0f : 2.0f, std::abs (base - top)));
                // round 190oj: FL's event mark in the Pattern layout — a line along the note's length at its value and a ring
                // head (two fills: cheaper than a stroked ellipse); Live's look keeps its filled dot
                if (! liveVelocity)
                    g.fillRect (juce::Rectangle<float> (x, std::round (top), juce::jmax (0.0f, (float) (n.length * pixelsPerTick) - 1.0f), 1.0f));
                g.fillEllipse (x - 3.0f, top - 3.0f, 7.0f, 7.0f);
                if (! liveVelocity)
                {
                    g.setColour (colour.withMultipliedBrightness (0.45f));
                    g.fillEllipse (x - 1.5f, top - 1.5f, 4.0f, 4.0f);
                    g.setColour (colour.brighter (0.3f)); // (the hover ring below)
                }
                if (hovered)
                    g.drawEllipse (x - 5.0f, top - 5.0f, 11.0f, 11.0f, 1.0f);
                // round 190pm: the Ratchets and Condition lanes name a note's value beside its mark ("4x", "2+4:4"), only on
                // the notes that have one
                if ((laneId() == laneRatchets && n.hasRatchets()) || (laneId() == laneCondition && n.hasCondition()))
                {
                    const auto label = laneId() == laneRatchets ? juce::String (noterepeat::ratchetCount (n)) + "x" : conditionText (n);
                    g.setColour (textPrimary.withAlpha (0.85f));
                    g.setFont (theme::font (theme::type::caption));
                    const auto ty = juce::jlimit ((float) lane.getY() + 14.0f, (float) lane.getBottom() - 14.0f, top - 15.0f);
                    textcache::drawText (g, label, juce::Rectangle<float> (x + 5.0f, ty, 90.0f, 13.0f).toNearestInt(), juce::Justification::centredLeft, false);
                }
            }

            if (drag == Drag::velocityLine && paintingLane == heldLane) // the line being drawn (in the lane it is drawn in)
            {
                g.setColour (textPrimary.withAlpha (0.8f));
                g.drawLine (juce::Line<int> (knifeFrom, knifeTo).toFloat(), 1.5f);
            }
        }
    }

    // --- time ruler --------------------------------------------------------
    {
        const auto ruler = juce::Rectangle<int> (keyboardWidth, rulerTop, grid.getWidth(), timelineHeight);
        g.setColour (bg2);
        g.fillRect (ruler);
        g.setColour (border);
        g.fillRect (ruler.withTop (ruler.getBottom() - 1));
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (ruler);
        g.setFont (theme::font (theme::type::caption));

        if (timeFrom >= 0 && timeTo > timeFrom) // the time selection on the ruler
        {
            const auto x0 = (float) tickToX ((double) timeFrom), x1 = (float) tickToX ((double) timeTo);
            g.setColour (accent.withAlpha (theme::alpha::fill));
            g.fillRect (juce::Rectangle<float> (x0, (float) rulerTop, x1 - x0, (float) timelineHeight - 1.0f));
            g.setColour (accent);
            g.fillRect (juce::Rectangle<float> (x0, (float) rulerTop, x1 - x0, 2.0f));
        }

        // View › "Ruler: song bars" (round 177d, LYNX's own; off = FL's pattern bars): the bar numbers the Playlist shows
        // where the pattern's first clip plays
        const auto songOrigin = songBarsRuler ? polish::patternSongOrigin (song, song.currentPattern) : std::nullopt;
        // (issue #504: the bars of the pattern's own signatures)
        const auto ownBars = metergrid::changes (pattern.markers);
        for (const auto& b : metergrid::barsBetween (pattern.markers, song.meter(), (std::int64_t) std::floor (juce::jmax (0.0, scrollTicks)), (std::int64_t) std::ceil (xToTick (grid.getRight())) + 1))
        {
            const auto x = (int) tickToX ((double) b.tick);
            g.setColour (textSecondary);
            g.drawVerticalLine (x, (float) rulerTop + 10.0f, (float) headerHeight);
            const std::int64_t number = ! songOrigin.has_value() ? (std::int64_t) b.number
                                        : ownBars ? (std::int64_t) (*songOrigin + b.tick < 0 ? 0 : song.barAt (*songOrigin + b.tick).number)
                                                  : polish::songBarNumber (*songOrigin, b.number - 1, bar);
            if (number > 0) // (round 190oj: in the ruler's top row, as FL draws them: centred in the whole ruler, "1" sat under the 4/4 flag)
                textcache::drawText (g, juce::String (number), x + 3, rulerTop, 40, 11, juce::Justification::centredLeft);
        }

        // the pattern's time markers (round 168g): a flag and the name in the ruler's lower half, like the Playlist's
        for (const auto& m : currentPattern (song).markers)
        {
            const auto x = (float) tickToX ((double) m.tick);
            if (x < (float) keyboardWidth - 120.0f || x > (float) ruler.getRight())
                continue;
            const auto colour = m.isSignature() ? textPrimary : accent;
            g.setColour (colour);
            g.fillRect (juce::Rectangle<float> (x, (float) rulerTop + 11.0f, 1.5f, (float) timelineHeight - 11.0f));
            juce::Path flag;
            flag.addTriangle (x, (float) rulerTop + 11.0f, x + 6.0f, (float) rulerTop + 14.0f, x, (float) rulerTop + 17.0f);
            g.fillPath (flag);
            auto label = lynx::utf8text::toJuce (m.name);
            if (label.isEmpty() && m.action != 0)
                label = tr (markers::actionName (m.action));
            auto textX = (int) x + 8;
            if (keyregions::isKeyMarker (m)) // round 190nu: FL's key marker shows a note before its key ("♪ C Major (Ionian)")
            {
                const auto cy = (float) rulerTop + 10.0f + (float) (timelineHeight - 11) * 0.5f;
                g.fillEllipse ((float) textX, cy + 1.0f, 4.5f, 3.5f);
                g.fillRect ((float) textX + 3.5f, cy - 6.0f, 1.0f, 8.0f);
                g.fillRect ((float) textX + 3.5f, cy - 6.0f, 3.0f, 1.0f);
                textX += 9;
            }
            textcache::drawText (g, label, textX, rulerTop + 10, keyregions::isKeyMarker (m) ? 160 : 110, timelineHeight - 11, juce::Justification::centredLeft);
        }

        if (playheadTick >= 0.0 && ! gpuPlayhead.isShowing())
        {
            const auto x = (float) tickToX (playheadTick);
            juce::Path tri;
            tri.addTriangle (x - 5, (float) rulerTop, x + 5, (float) rulerTop, x, (float) rulerTop + 8);
            g.setColour (playhead);
            g.fillPath (tri);
        }
    }

    // --- keyboard ------------------------------------------------------------
    // flat keys; every C is labelled with its octave, the other white keys too when the rows are tall
    // enough; the key under the mouse (and the one sounding) are lit
    // (round 190ki, perf: all of it lies within `keys`; a playhead column elsewhere skips the 128 keys, their labels and
    // the gradient)
    if (const auto keys = juce::Rectangle<int> (0, headerHeight, keyboardWidth, grid.getHeight()); g.clipRegionIntersects (keys))
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (keys);
        g.setColour (bg0);
        g.fillRect (keys);
        const auto fontHeight = gesture::labelHeight (rowHeight);
        const auto blackWidth = blackKeyWidth;
        // (round 190jo, perf: FL's white-key gradient is filled once over the column; the keys at rest draw nothing more)
        if (! folded())
        {
            g.setGradientFill (juce::ColourGradient (keyWhite.withMultipliedBrightness (0.93f), 0.0f, 0.0f,
                                                     keyWhite.interpolatedWith (juce::Colours::white, 0.33f), (float) keyboardWidth, 0.0f, false));
            g.fillRect (keys.withWidth (keyboardWidth - 1));
        }
        static const std::map<int, std::string> noLabels;
        const auto selectedChannel = engine.getSelectedChannel();
        const auto& ownLabels = selectedChannel >= 0 && selectedChannel < (int) song.channels.size()
                                    ? song.channels[(std::size_t) selectedChannel].keyLabels : noLabels;
        // a Drum Rack's pad names on its keys (round 190ec, Live's note editor); a key label of the user's wins
        std::map<int, std::string> padLabels;
        if (selectedChannel >= 0 && selectedChannel < (int) song.channels.size() && rack::isDrumRack (song.channels[(std::size_t) selectedChannel]))
        {
            padLabels = rack::padNames (*rack::rackOf (song.channels[(std::size_t) selectedChannel].patcher));
            for (const auto& [key, label] : ownLabels)
                padLabels[key] = label;
        }
        const auto& labels = padLabels.empty() ? ownLabels : padLabels;

        // folded to the scale (round 166d) the keys no longer alternate like a piano: one full-width named row each
        const auto list = folded();
        const auto piano = pianokeys::whiteKeysMeet (keyStyle) && ! list;
        const auto flKeys = keyStyle == pianokeys::Style::fl && ! list; // (round 190oo O-2: FL 2026's keyboard, the default)
        // round 190jo (design190ia FM-17): FL's white keys shade from a light grey at the left to near-white at the right
        // (the column's gradient above); its C keys are a step darker (FL: #B0B4BB against #D0D4DB-#E9EDF4)
        const auto fillKey = [&] (int key, juce::Colour colour, juce::Rectangle<int> r) {
            const auto isC = key % 12 == 0 && ! (isBlackKey (key) && ! list);
            if (colour == keyWhite && ! list)
            {
                if (! isC)
                    return; // (the gradient is there)
                g.setColour (juce::Colours::black.withAlpha (0.10f));
            }
            else
                g.setColour (isC && colour != accent ? colour.withMultipliedBrightness (0.9f) : colour);
            g.fillRect (r);
        };
        const auto fillBlack = [&] (juce::Colour colour, juce::Rectangle<int> r) {
            g.setColour (colour);
            g.fillRect (r);
        };
        const auto keyColour = [&] (int key) {
            const auto black = isBlackKey (key) && ! list;
            const auto pressed = key == previewKey || isLit (key);
            auto colour = black ? keyBlack : keyWhite; // (no scale tint on the keys: FL draws the piano as it is, round 190kd)
            if (key == hover.key && ! pressed)
                colour = colour.interpolatedWith (accent, black ? 0.35f : 0.22f);
            return pressed ? accent : colour;
        };
        const auto labelClass = scaleIndex() > 0 ? scaleRoot() : 0; // (once per paint)
        const auto labelMode = notenames::keyLabelMode();                // (round 190vt: FL's Key labels)
        const auto scaleShown = isAutoScale() ? autoKey >= 0 : scaleIndex() > 0;
        // FL's black keys at rest (round 190oo O-2): dark at the left to lighter at the tip (FL 2026: #2a2b2d -> #4e4f51),
        // six solid steps of the shade per key (a gradient fill, or one rectangle list per step, cost +1.7 % of the
        // Piano roll's frame, --paintbench); a lit (hovered, pressed) black key is filled in its own colour
        constexpr int shadeSteps = 6;
        juce::Colour shade[shadeSteps];
        for (int k = 0; k < shadeSteps; ++k)
            shade[k] = keyBlack.interpolatedWith (keyWhite, 0.18f * ((float) k + 0.5f) / (float) shadeSteps);
        for (int key = 0; key < 128; ++key)
        {
            const auto y = keyToY (key);

            if (! rows.shown (key) || y > keys.getBottom() || y + rowHeight < keys.getY())
                continue;

            const auto black = isBlackKey (key) && ! list;
            const auto pressed = key == previewKey || isLit (key);
            const auto hovered = key == hover.key && ! pressed;
            const auto colour = keyColour (key);
            const auto width = black ? blackWidth : keyboardWidth - 1;

            if (piano)
            {
                // "Piano keys" (round 190j, discussion #136): the white keys meet behind the black key, each in its own
                // colour (hover, pressed, scale), with a dark line between every two white keys
                // (FL's keys, round 190oo O-2: no line through the black keys' rows, and a faint one, FL's #c6cad0 on
                // #e3e7ee, between B / C and E / F)
                const auto line = flKeys ? juce::Colours::black.withAlpha (0.13f) : bg0.withAlpha (0.85f);
                if (black)
                {
                    const auto upper = pianokeys::upperPart (rowHeight);
                    // (FL's keys: the white keys only right of the black key, which the gradient above already filled)
                    const auto whiteX = flKeys ? blackWidth : 0;
                    fillKey (juce::jmin (127, key + 1), keyColour (juce::jmin (127, key + 1)), { whiteX, y, keyboardWidth - 1 - whiteX, upper });
                    fillKey (juce::jmax (0, key - 1), keyColour (juce::jmax (0, key - 1)), { whiteX, y + upper, keyboardWidth - 1 - whiteX, rowHeight - upper });
                    // the black key: a little shorter than its row when there is room, so the white shows around it
                    const auto inset = rowHeight >= 12 ? 1 : 0;
                    if (flKeys)
                    {
                        if (colour != keyBlack)
                            fillBlack (colour, { 0, y + inset, blackWidth, rowHeight - 2 * inset });
                        else
                            // round 190qu (Discord 11-24, sidthenugget): each step runs to the key's tip, over the one
                            // before it. Side by side, at a desktop scale of 125 % / 150 % a step's edge falls inside a
                            // pixel that both rectangles only partly covered: the white key showed through as a light
                            // line down every black key ("the black keys look broken")
                            for (int k = 0; k < shadeSteps; ++k)
                            {
                                const auto x0 = blackWidth * k / shadeSteps;
                                g.setColour (shade[k]);
                                g.fillRect (x0, y + inset, blackWidth - x0, rowHeight - 2 * inset);
                            }
                    }
                    else
                    {
                        g.setColour (line);
                        g.drawHorizontalLine (y + upper, (float) blackWidth, (float) (keyboardWidth - 1));
                        g.setColour (bg0);
                        g.fillRect (0, y + inset, blackWidth + 1, rowHeight - 2 * inset);
                        fillBlack (colour, { 0, y + inset, blackWidth, rowHeight - 2 * inset });
                        if (! pressed && rowHeight >= 12) // a light edge along the top, as on a real black key
                        {
                            g.setColour (keyWhite.withAlpha (0.14f));
                            g.drawHorizontalLine (y + inset, 0.0f, (float) blackWidth);
                        }
                    }
                }
                else
                {
                    fillKey (key, colour, { 0, y, width, rowHeight });
                    if (pianokeys::lineBelow (key))
                    {
                        g.setColour (line);
                        g.drawHorizontalLine (y + rowHeight - 1, 0.0f, (float) width);
                    }
                }
            }
            else
            {
                if (black)
                {
                    g.setColour (bg0); // (the row right of the black key stays dark, over the column's white gradient)
                    g.fillRect (width, y, keyboardWidth - 1 - width, rowHeight);
                    fillBlack (colour, { 0, y, width, rowHeight });
                }
                else
                    fillKey (key, colour, { 0, y, width, rowHeight });
                g.setColour (black ? bg0 : keyWhite.darker (0.3f));
                g.drawHorizontalLine (y + rowHeight - 1, 0.0f, (float) width);
            }

            // the octave name on each C; with a chosen scale on each root, as FL labels it (round 190kd: "A3", "A4" in A minor)
            const auto isC = key % 12 == labelClass;

            // round 190vt (QW-F15): FL's Key labels (core/NoteNames.h labelsKey): Root notes by default (as round 190jo FM-17:
            // only the Cs / roots, larger and bold), None, All notes, Highlighted notes, White notes only; the other names
            // once the rows are tall enough to read; a folded list names each row
            const auto named = notenames::labelsKey (key, isC, labelMode == notenames::KeyLabels::highlighted && inScale (key), scaleShown)
                               && (isC || rowHeight >= 8);
            const auto everyKey = named && ! isC;
            if (named || hovered || pressed || (list && rowHeight >= 8))
            {
                g.setFont (isC && ! list ? theme::font (juce::jmin (theme::type::body, fontHeight + 1.0f), true) : theme::font (fontHeight, isC));
                // (round 190oo PAT-15: the hovered white key's name in the C keys' full ink, 11.9:1; it was at 55 %)
                g.setColour (pressed ? onAccent : black ? textPrimary.withAlpha (hovered ? 1.0f : 0.85f) : isC || hovered ? bg0 : bg0.withAlpha (everyKey ? 0.72f : 0.55f));
                const auto area = black ? juce::Rectangle<int> (2, y, blackWidth - 4, rowHeight)
                                  : isC  ? juce::Rectangle<int> (8, y, keyboardWidth - 13, rowHeight)
                                         : juce::Rectangle<int> (blackWidth, y, keyboardWidth - blackWidth - 5, rowHeight);
                textcache::drawText (g, keyName (key), area, black ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
            }

            // a key label (FL 2026's custom key labels) replaces the name on the white part of the key
            if (const auto label = labels.find (key); label != labels.end() && rowHeight >= 8)
            {
                const auto area = juce::Rectangle<int> (black ? blackWidth + 2 : 3, y, keyboardWidth - (black ? blackWidth + 2 : 3) - 4, rowHeight);
                g.setColour (black ? keyWhite : colour);
                g.fillRect (area);
                g.setFont (theme::font (fontHeight, false));
                g.setColour (pressed ? onAccent : bg0);
                g.drawFittedText (lynx::utf8text::toJuce (label->second), area.reduced (1, 0), juce::Justification::centredLeft, 1, 1.0f);
            }
            if (! padRows.empty()) // (a Drum Rack's pad rows: a strip at the right in the key's piano colour, as Live's list)
            {
                g.setColour (isBlackKey (key) ? keyBlack : keyWhite.darker (0.25f));
                g.fillRect (keyboardWidth - 12, y, 11, rowHeight - 1);
            }
        }

        g.setColour (border);
        g.fillRect (keyboardWidth - 1, keys.getY(), 1, keys.getHeight());
    }

    // velocity lane label
    for (int laneIndex = 0; laneIndex <= (int) stacked.size(); ++laneIndex) // (round 190on: each stacked lane too)
    {
        const LaneScope laneScope (*this, laneIndex < (int) stacked.size() ? laneIndex : -1);
        {
            const auto lane = velocityArea();
            g.setColour (bg2);
            g.fillRect (0, lane.getY(), keyboardWidth, lane.getHeight());
            // the property combo sits here; round 190mf (DL-80): Live's value at the hovered / dragged marker's height
            if (liveVelocityReadout.note >= 0)
            {
                g.setColour (juce::Colour (181, 181, 181));
                g.setFont (theme::font (theme::type::caption, true));
                const auto low = (float) lane.getBottom() - 12.0f, high = juce::jmin (low, (float) lane.getY() + 24.0f); // (under the lane's combo)
                const auto y = juce::jlimit (high, low, liveVelocityReadout.y - 6.0f);
                textcache::drawText (g, juce::String (liveVelocityReadout.value), juce::Rectangle<float> (4.0f, y, (float) keyboardWidth - 10.0f, 12.0f),
                                     juce::Justification::centredRight, false);
            }
        }
    }

    if (mpeStacked) // round 190jd: the MPE tab's left column (icons, scales), its footer and the hovered value
        paintMpeTabFrame (g);

    // the event editor's divider (round 190fz): FL's 10 px bar, a dark line at its top and bottom, lighter than the
    // grid, with a grip of five 2 px dots 4 px apart in its middle (FL's SplitterPaint: darker than the bar at rest,
    // lighter when a pane is folded away, the highlight colour while it is dragged; FL shot: triage190j/FL-pianoroll.png)
    if (const auto divider = eventPaneBarArea(); ! divider.isEmpty() && g.clipRegionIntersects (divider))
    {
        g.setColour (bg3);
        g.fillRect (divider);
        g.setColour (bg0);
        g.fillRect (divider.getX(), divider.getY(), divider.getWidth(), 1);
        g.fillRect (divider.getX(), divider.getBottom() - 1, divider.getWidth(), 1);
        const auto top = headerHeight, bottom = juce::jmax (headerHeight, getHeight() - evpane::barThickness);
        const auto atEnd = eventPaneBarTop <= top || eventPaneBarTop >= bottom;
        g.setColour (drag == Drag::eventPaneBar && ! atEnd ? accent : atEnd ? textSecondary : bg1);
        const auto centre = divider.getCentre();
        for (int i = -2; i <= 2; ++i)
            g.fillRect (centre.x + i * 4 - 1, centre.y - 1, 2, 2);
    }

    // round 190uo (issue #383): the band between the overview strip and the ruler (FL 2026: a lighter 2 px band), as the
    // Playlist's (round 190rs)
    if (g.clipRegionIntersects ({ keyboardWidth, rulerTop - overviewGap, getWidth() - keyboardWidth - zoomWheelSize, overviewGap }))
    {
        g.setColour (bg4);
        g.fillRect (keyboardWidth, rulerTop - overviewGap, getWidth() - keyboardWidth - zoomWheelSize, overviewGap);
    }

    // the zoom wheel (round 190j): FL's small square with a mark in its middle, at the end of the time scroll bar
    {
        const auto wheel = zoomWheelArea().toFloat().reduced (1.0f);
        const auto over = drag == Drag::keyZoom || zoomWheelHover;
        g.setColour (bg2);
        g.fillRect (zoomWheelArea());
        g.setColour (over ? bg5 : bg4);
        g.fillRoundedRectangle (wheel, 2.0f);
        g.setColour (over ? textPrimary : textSecondary);
        g.fillRect (juce::Rectangle<float> (4.0f, 5.0f).withCentre (wheel.getCentre()));
    }

    // top-left corner: channel name
    g.setColour (bg3);
    g.fillRect (0, 0, keyboardWidth, toolbarHeight);
    g.setColour (bg2);
    g.fillRect (0, toolbarHeight, keyboardWidth, headerHeight - toolbarHeight);
    g.setColour (border);
    g.fillRect (0, headerHeight - 1, keyboardWidth, 1);
    g.fillRect (keyboardWidth - 1, 0, 1, headerHeight);

    if (channel < (int) song.channels.size())
    {
        const auto& ch = song.channels[(std::size_t) channel];
        g.setColour (ch.colour != 0 ? theme::tame (juce::Colour (ch.colour)) : accent);
        g.fillRoundedRectangle (4.0f, (float) toolbarHeight + 6.0f, 3.0f, (float) (headerHeight - toolbarHeight) - 12.0f, 1.0f);
        g.setColour (textPrimary);
        g.setFont (theme::font (theme::type::caption, true));
        textcache::drawFittedText (g, lynx::utf8text::toJuce (ch.name), 11, toolbarHeight, keyboardWidth - 14, headerHeight - toolbarHeight,
                          juce::Justification::centredLeft, 2, 1.0f);
        // Freeze (round 190ay): the frozen mark over the notes' top right corner, with what to do
        if (ch.freeze.on())
        {
            const auto text = tr ("Frozen: Unfreeze to edit");
            g.setFont (theme::font (theme::type::caption, true));
            const auto grid = gridArea();
            const auto width = juce::jmin (grid.getWidth() - 8, 34 + juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text));
            if (width > 40)
            {
                const auto pill = juce::Rectangle<float> ((float) grid.getRight() - (float) width - 6.0f, (float) grid.getY() + 6.0f, (float) width, 20.0f);
                theme::fillRoundRect (g, pill, theme::radius::md, bg1.withAlpha (0.88f));
                theme::drawFrozenTag (g, juce::Rectangle<float> (pill.getX() + 4.0f, pill.getCentreY() - 6.5f, 14.0f, 13.0f), info.withAlpha (0.85f), bg1);
                g.setColour (textSecondary);
                g.drawText (text, pill.withTrimmedLeft (24.0f).withTrimmedRight (6.0f), juce::Justification::centredLeft, true);
            }
        }
    }

    // round gap190og (detail-047): Live's footer under the lanes (its Velocity Controls are child buttons): a 1 px #242424
    // line, then #363636 [SHOT live-01-velocity-lane.png y 977…994]
    if (const auto footer = liveFooterHeight(); footer > 0)
    {
        const auto top = getHeight() - footer;
        g.setColour (juce::Colour (0xff242424));
        g.fillRect (0, top, getWidth(), 1);
        g.setColour (theme::livelook::surface);
        g.fillRect (0, top + 1, getWidth(), footer - 1);
    }

    // round 190mr (DE-63, capture 190mr prhold): FL's hold ring, a thin light arc at the mouse growing clockwise from 12
    // o'clock between 390 and 750 ms of a still press
    if (holdRing && hold != Hold::none)
    {
        const auto elapsed = (int) (juce::Time::getMillisecondCounter() - holdSince);
        const auto t = juce::jlimit (0.0f, 1.0f, (float) (elapsed - holdRingFromMs) / (float) (holdMs - holdRingFromMs));
        if (t > 0.0f)
        {
            juce::Path arc;
            const auto c = holdRingAt.toFloat();
            arc.addCentredArc (c.x, c.y, 6.5f, 6.5f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * t, true);
            g.setColour (juce::Colour (0xffdfe6e6));
            g.strokePath (arc, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

// --- mouse -------------------------------------------------------------------

int PianoRollComponent::noteAt (int x, int y, bool& onRightEdge) const
{
    bool left = false;
    return noteAt (x, y, onRightEdge, left);
}

int PianoRollComponent::noteAt (int x, int y, bool& onRightEdge, bool& onLeftEdge) const
{
    // the same hit test as the hover (cursor and highlight), so a click does what the cursor showed
    const auto h = hoverAt ({ x, y });
    onRightEdge = h.zone == gesture::Zone::rightEdge;
    onLeftEdge = h.zone == gesture::Zone::leftEdge;
    return gridArea().contains (x, y) ? h.note : -1;
}

int PianoRollComponent::ghostAt (int x, int y) const
{
    if (! showGhosts)
        return -1;

    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto key = yToKey (y);

    for (int i = (int) notes.size() - 1; i >= 0; --i)
    {
        const auto& n = notes[(std::size_t) i];

        if (! edits (n) && n.key == key && ghostShown (n.channel)
            && (nolength::is (n) ? noteRect (n).contains ((float) x, (float) y) : x >= tickToX ((double) n.start) && x < tickToX ((double) (n.start + n.length))))
            return i;
    }

    return -1;
}

float PianoRollComponent::keyVelocityAt (int x, int key) const
{
    // FL: a click near the left of a key plays it softly, at its right end at full velocity (black keys are shorter)
    return gesture::keyClickVelocity ((double) x, (double) (isBlackKey (key) ? keyboardWidth * 3 / 5 : keyboardWidth - 1));
}

void PianoRollComponent::previewOn (int key, float velocity)
{
    // one preview note at a time; it remembers its channel, so a channel switch meanwhile can't strand it
    previewNotes.releaseAll();
    previewKey = key;
    previewNotes.press (engine.getSelectedChannel(), key, velocity);
    repaint (0, headerHeight, keyboardWidth, getHeight());
}

void PianoRollComponent::previewEdit (int key, float velocity)
{
    if (gesture::previewsEditedNote (engine.getTransport().playing.load(), previewWhilePlaying))
        previewOn (key, velocity);
}

void PianoRollComponent::previewOff()
{
    previewNotes.releaseAll();

    if (previewKey >= 0)
    {
        previewKey = -1;
        repaint (0, headerHeight, keyboardWidth, getHeight());
    }
}

void PianoRollComponent::visibilityChanged()
{
    if (! isShowing()) // hidden mid-gesture (window closed, tab switched): nothing keeps sounding
    {
        previewOff();
        stopListening();
    }
}

// The note properties the bottom lane edits: FL's (velocity, pan, fine pitch, release, Mod X / Y: its "Control" list,
// FLEngine strings "Note release", "Note modulation X / Y"), then Live 12's Chance and Velocity Range (round 187c, LYNX
// additions marked "(LYNX)")
void PianoRollComponent::addNoteLanes()
{
    laneBox.addItem (tr ("Velocity"), laneVelocity);
    laneBox.addItem (tr ("Pan"), lanePan);
    laneBox.addItem (tr ("Fine pitch"), laneFinePitch);
    laneBox.addItem (tr ("Release"), laneRelease);
    laneBox.addItem (tr ("Mod X"), laneModX);
    laneBox.addItem (tr ("Mod Y"), laneModY);
    laneBox.addItem (tr ("Chance"), laneChance);
    laneBox.addItem (tr ("Velocity range (LYNX)"), laneVelocityRange);
    // round 190pm (research190oe P19): the notes' ratchets, their velocity bend and their Condition (LYNX additions)
    laneBox.addItem (tr ("Ratchets (LYNX)"), laneRatchets);
    laneBox.addItem (tr ("Ratchet velocity (LYNX)"), laneRatchetVelocity);
    laneBox.addItem (tr ("Condition (LYNX)"), laneCondition);
    // MPE stage 2 (round 190hy, issue #108): each note's own pitch bend / slide (CC 74) / pressure curve, as Live 11+'s
    // note expression lanes (LYNX additions: FL 2026 has no per-note curves)
    laneBox.addItem (tr ("MPE pitch bend"), laneMpePitch);
    laneBox.addItem (tr ("MPE slide"), laneMpeSlide);
    laneBox.addItem (tr ("MPE pressure"), laneMpePressure);
}

float PianoRollComponent::laneValue (const Note& n) const
{
    switch (laneId())
    {
        case lanePan: return (n.pan + 1.0f) * 0.5f;
        case laneFinePitch: return finepitch::laneOf (n.finePitch); // (FL's ±1200 cents, issue #540)
        case laneRelease: return n.release;
        case laneModX: return n.modX;
        case laneModY: return n.modY;
        case laneChance: return n.chance;
        case laneVelocityRange: return (n.velocityRange + 1.0f) * 0.5f;
        case laneRatchets: return (float) (noterepeat::ratchetCount (n) - 1) / (float) (noterepeat::maxRatchets - 1);
        case laneRatchetVelocity: return (n.ratchetVelocity + 1.0f) * 0.5f;
        case laneCondition:
        {
            const auto preset = noteconditions::presetOf (n); // (a cycle of several passes: at the top)
            return preset < 0 ? 1.0f : (float) preset / (float) (noteconditions::presetCount - 1);
        }
        case laneMpePitch: return 0.5f; // (the MPE lanes edit curves, not one value: round 190hy)
        case laneMpeSlide: return n.modX;
        case laneMpePressure: return mpe::pressureOfModY (n.modY);
        default: return n.velocity;
    }
}

void PianoRollComponent::setLaneValue (Note& n, float v) const
{
    v = juce::jlimit (0.0f, 1.0f, v);

    switch (laneId())
    {
        case lanePan: n.pan = std::abs (v - 0.5f) < 0.02f ? 0.0f : v * 2.0f - 1.0f; break;   // snaps to center
        case laneFinePitch: n.finePitch = std::round (finepitch::centsOfLane (v) / finepitch::centsPerFlStep) * finepitch::centsPerFlStep; break; // (FL's 10-cent steps)
        case laneRelease: n.release = v; break;
        case laneModX: n.modX = v; break;
        case laneModY: n.modY = v; break;
        case laneChance: n.chance = std::round (v * 100.0f) / 100.0f; break; // whole percents, as Live shows them
        case laneVelocityRange: // whole Live velocity steps (1/127); snaps to none
            n.velocityRange = std::abs (v - 0.5f) < 0.02f ? 0.0f : std::round ((v * 2.0f - 1.0f) * 127.0f) / 127.0f;
            break;
        case laneRatchets: // 1 … 8 strikes, in steps (1 = none)
        {
            const auto strikes = 1 + juce::roundToInt (v * (float) (noterepeat::maxRatchets - 1));
            n.ratchets = strikes > 1 ? strikes : 0;
            break;
        }
        case laneRatchetVelocity: // whole percents; snaps to none
            n.ratchetVelocity = std::abs (v - 0.5f) < 0.02f ? 0.0f : std::round ((v * 2.0f - 1.0f) * 100.0f) / 100.0f;
            break;
        case laneCondition: noteconditions::apply (n, noteconditions::preset (juce::roundToInt (v * (float) (noteconditions::presetCount - 1)))); break;
        case laneMpePitch:
        case laneMpeSlide:
        case laneMpePressure: break; // (curves: the MPE lanes' own gestures edit them)
        default: n.velocity = v; break;
    }
}

// round 190pm: what a lane value reads as in the hint bar while it is set ("4 strikes", "+20%", "2:4"); "" = a percent
juce::String PianoRollComponent::laneValueText (float v) const
{
    v = juce::jlimit (0.0f, 1.0f, v);
    Note n;
    switch (laneId())
    {
        case laneRatchets:
        {
            setLaneValue (n, v);
            const auto strikes = noterepeat::ratchetCount (n);
            return strikes <= 1 ? tr ("No ratchets") : tr ("{0} strikes", { juce::String (strikes) });
        }
        case laneRatchetVelocity:
            setLaneValue (n, v);
            return (n.ratchetVelocity > 0.0f ? "+" : "") + juce::String (juce::roundToInt (n.ratchetVelocity * 100.0f)) + "%";
        case laneCondition:
            setLaneValue (n, v);
            return conditionText (n);
        default: return {};
    }
}

juce::String PianoRollComponent::conditionText (const Note& n)
{
    if (! n.hasCondition())
        return tr ("Always");
    juce::StringArray parts;
    if (n.condition != notecondition::always)
        parts.add (tr (noteconditions::occurrenceName (n.condition)));
    if (n.cycle > 1)
        parts.add (noteconditions::cycleText (n.cycle, n.cycleMask));
    return parts.joinIntoString (", ");
}

bool PianoRollComponent::laneIsBipolar() const
{
    const auto id = laneId();
    return id == lanePan || id == laneFinePitch || id == laneVelocityRange || id == laneRatchetVelocity || id == laneMpePitch || (id >= eventLaneIdBase && id < clipLaneIdBase);
}

bool PianoRollComponent::laneIsChance() const { return laneId() == laneChance; }

void PianoRollComponent::applyVelocity (int fromX, int toX, int y)
{
    const auto lane = velocityArea();
    applyLaneValue (toX, juce::jlimit (0.0f, 1.0f, (float) (lane.getBottom() - 2 - y) / (float) (lane.getHeight() - 8)), fromX);
}

void PianoRollComponent::applyLaneValue (int toX, float value, int fromX)
{
    const auto lo = juce::jmin (fromX, toX) - 3, hi = juce::jmax (fromX, toX) + 3;
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<int> hits;

    for (auto i : selectionOrAll())
    {
        const auto x = (int) tickToX ((double) notes[(std::size_t) i].start);

        if (x >= lo && x <= hi)
            hits.push_back (i);
    }

    if (! hits.empty())
        editNotes ([this, &hits, value] (Pattern& p) {
            for (auto i : hits)
                setLaneValue (p.notes[(std::size_t) i], value);
            if (laneIsChance())
                notetools::spreadGroupChance (p, hits); // a probability group has one Chance
        });
}

void PianoRollComponent::togglePorta()
{
    const auto target = selectionOrAll();

    if (target.empty())
        return;

    // like mute: if any note lacks porta, enable it on all; otherwise disable
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto porta = std::any_of (target.begin(), target.end(), [&notes] (int i) { return ! notes[(std::size_t) i].porta; });
    editNotes ([&target, porta] (Pattern& p) {
        for (auto i : target)
            p.notes[(std::size_t) i].porta = porta;
    });
}

void PianoRollComponent::adoptNoteProperties (const Note& n)
{
    // FL (PianoPanelMouseUp 0xe67110): SlideBtn.Down := the note slides, PortaBtn.Down := its porta bit, the editor's note
    // colour := its colour (velocity, pan, release, fine pitch, mod X / Y: the template, taken at the press; round 166e)
    slideButton.setToggleState (n.slide, juce::dontSendNotification);
    portaButton.setToggleState (n.porta, juce::dontSendNotification);
    if (const auto colour = juce::jlimit (0, noteColourCount - 1, n.colour); colour != noteColour)
    {
        noteColour = colour;
        colourButton.colourIndex = colour;
        colourButton.repaint();
    }
}

juce::Rectangle<int> PianoRollComponent::noteBoundsForTests (int index) const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    return index >= 0 && index < (int) notes.size() ? noteRect (notes[(std::size_t) index]).toNearestInt() : juce::Rectangle<int>();
}

juce::Rectangle<int> PianoRollComponent::emptyTitleStripForTests() const
{
    // (the right end of the last control shown in the row: an empty chord label shows nothing)
    auto right = 0;
    for (auto* c : getChildren())
        if (c->isVisible() && ! c->getBounds().isEmpty() && c->getY() < toolbarHeight && c->getBottom() > 0
            && ! (c == &chordLabel && chordLabel.getText().isEmpty()))
            right = juce::jmax (right, c->getRight());
    return { right, 0, juce::jmax (0, getWidth() - titleInsetRight - right), toolbarHeight };
}

void PianoRollComponent::setNotesMuted (bool mute)
{
    const auto target = selectionOrAll();

    if (target.empty())
        return;

    editNotes ([&target, mute] (Pattern& p) {
        for (auto i : target)
            p.notes[(std::size_t) i].muted = mute;
    });
}

void PianoRollComponent::paintNoteAt (std::int64_t start, int key, bool monophonic)
{
    // a brush stroke lays single notes (or the chosen chord) at the default length
    Note n;
    noteTemplate.applyTo (n);
    n.start = juce::jmax<std::int64_t> (0, start);
    n.length = paintLength;
    n.key = key;
    n.channel = engine.getSelectedChannel();
    n.slide = slideButton.getToggleState();
    n.porta = portaButton.getToggleState(); // (issue #523: FL's Porta toggle, as Slide)
    n.colour = noteColour;

    std::vector<Note> stamp;
    for (const auto k : stampKeys (n.key, n.start)) // (the chord stamp; round 190nu: or the Scale degree chord)
    {
        auto chordNote = n;
        chordNote.key = k;
        stamp.push_back (chordNote);
    }

    editNotes ([&] (Pattern& p) {
        if (monophonic) // Shift (or no Shift with "Monophonic painting"): the new note replaces what this channel plays then
        {
            std::vector<int> overlapping;
            for (int i = 0; i < (int) p.notes.size(); ++i)
            {
                const auto& o = p.notes[(std::size_t) i];
                if (o.channel == n.channel && o.start < n.start + n.length && o.start + o.length > n.start)
                    overlapping.push_back (i);
            }
            noteedit::remove (p, overlapping);
        }

        noteedit::paste (p, stamp, 0);
    });
}

juce::Rectangle<int> PianoRollComponent::zoomWheelArea() const
{
    // FL's VZoomSelect: the small square at the right end of the time scroll bar, over the vertical scroll bar
    return { getWidth() - zoomWheelSize, toolbarHeight, zoomWheelSize, overviewHeight };
}

int PianoRollComponent::zoomAnchorKey() const
{
    // FL (FUN_00e83850, REA round 167t): the middle of the notes in view, or the middle of the view
    const auto grid = gridArea();
    const auto top = yToKey (grid.getY()), bottom = yToKey (grid.getBottom() - 1);
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<int> keys;
    for (auto i : channelNotes())
        if (const auto key = notes[(std::size_t) i].key; key <= top && key >= bottom)
            keys.push_back (key);
    return gesture::zoomWheelAnchor (keys, top, bottom);
}

void PianoRollComponent::setRowHeightAround (int height, int key, int centreY)
{
    rowHeight = juce::jlimit (gesture::minKeyHeight, gesture::maxKeyHeight, height);
    scrollY = juce::jlimit (0, juce::jmax (0, rows.count * rowHeight - gridArea().getHeight()), rowFor (key) * rowHeight + rowHeight / 2 - (centreY - headerHeight));
    updateScrollBars();
    repaint();
}

void PianoRollComponent::beginKeyZoom (const juce::MouseEvent& e)
{
    drag = Drag::keyZoom;
    keyZoomKey = zoomWheelArea().contains (e.getPosition()) ? zoomAnchorKey() : yToKey (e.y);
    keyZoomStartRow = rowHeight;
    keyZoomCentreY = keyToY (keyZoomKey) + rowHeight / 2;
    keyZoomDrag.begin (e.y);
    e.source.enableUnboundedMouseMovement (true); // FL hides the pointer while the zoom follows the travel
}

void PianoRollComponent::beginTimeZoom (const juce::MouseEvent& e)
{
    drag = Drag::timeZoom;
    const auto width = (double) juce::jmax (1, gridArea().getWidth());
    timeZoomDrag.begin (width / pixelsPerTick, scrollTicks + width * 0.5 / pixelsPerTick, e.x, e.y);
    e.source.enableUnboundedMouseMovement (true);
}

void PianoRollComponent::mouseDown (const juce::MouseEvent& e)
{
    if (touchInput.mouseDown (e)) // round 190pm (P23): a finger in Touch mode is held back until it means something
        return;
    const AudioEngine::UndoGesture undoGesture (engine, AudioEngine::UndoGesture::begin); // (round 190jv: one undo step per gesture)
    // round 190rw: the press's own edits are done when it returns: from then on a song change is someone else's
    dragAbandoned = false;
    adoptOnRelease = false; // (issue #523: set below when the press grabs or makes a note)
    const struct ArmWatch
    {
        PianoRollComponent& p;
        ~ArmWatch()
        {
            p.dragWatch.arm (p.engine);
            p.dragNotesPrint = p.notesPrint();
        }
    } armWatch { *this };
    followEditStamp = engine.getPublishCount(); // (round 190im, R15)
    // round 190qe: a zoom glide lands; the press is kept in the song (a selection box's corner while the view runs); the
    // selection before the press is what "Restore selection" brings back if this click replaces it
    settleViewGlide();
    edgeScroller.stop();
    edgeDragEvent.reset();
    dragDownTick = xToTick (e.x);
    dragDownContentY = e.y + scrollY;
    selectionAtPress = noteKeys (selection);
    if (engine.getSong().channels.empty())
        return;

    // round 190on (P10): the line between two stacked lanes drags their heights; a press in a stacked lane works on that
    // lane until the release (velocityArea() and the lane's id are that lane's meanwhile)
    heldLane = boundaryDrag = -1;
    enterLane (-1);
    if (! stacked.empty())
    {
        if (const auto k = laneBoundaryAt (e.getPosition()); k >= 0 && e.mods.isLeftButtonDown())
        {
            boundaryDrag = k;
            boundaryLastY = e.y;
            return;
        }
        if (const auto i = stackedLaneAt (e.getPosition()); i >= 0)
        {
            heldLane = i;
            enterLane (i);
        }
    }

    downMods = e.mods;
    startedOnEmpty = erasedSomething = holdExpired = false;

    // FL's middle + right click (round 190mp, DE-62; capture 190mp A3.2): the second button's press opens the main menu at
    // the mouse with the tools' "Mode" column on its left; whatever the first press began stops
    if (e.mods.isMiddleButtonDown() && e.mods.isRightButtonDown())
    {
        showToolModeMenu();
        return;
    }

    const auto onKeyboard = e.x < keyboardWidth && e.y >= headerHeight && e.y < gridArea().getBottom();
    hover = {};
    gliding = false;

    // the zoom wheel (round 190j, discussion #10; FL's VZoomSelect): drag up = taller keys, one level (2 px) per 4 px of
    // travel, per 16 px with Ctrl
    if (zoomWheelArea().contains (e.getPosition()))
    {
        if (e.mods.isLeftButtonDown() || e.mods.isMiddleButtonDown())
            beginKeyZoom (e);
        return;
    }

    // the event editor's divider (round 190fz, FL's TQuickSplitter): left-drag moves it, a double-click or a right-click
    // (swapped on release) gives the alternate size, a middle-click the default place
    if (eventPaneBarArea().contains (e.getPosition()))
    {
        if (e.mods.isMiddleButtonDown())
            resetEventPane();
        else if (e.mods.isRightButtonDown())
            drag = Drag::eventPaneAlternate;
        else if (e.mods.isLeftButtonDown() && e.getNumberOfClicks() >= 2)
            toggleEventPaneAlternate();
        else if (e.mods.isLeftButtonDown())
        {
            drag = Drag::eventPaneBar;
            eventPaneGrab = e.y - eventPaneBarTop;
            repaint (eventPaneBarArea());
        }
        return;
    }
    // FL (TLEventPanelDblClick): a double-click on the event target panel, left of the event editor, swaps it too
    if (! fitKeysToNotes && e.mods.isLeftButtonDown() && e.getNumberOfClicks() >= 2 && e.x < keyboardWidth && e.y >= velocityArea().getY())
    {
        toggleEventPaneAlternate();
        return;
    }

    if (e.mods.isMiddleButtonDown())
    {
        // FL 2026 (round 167t, issue #26): middle-drag on the keyboard and Ctrl+middle-drag on the notes zoom
        // vertically around the key under the mouse; middle-drag on the ruler and Alt+middle-drag on the notes
        // zoom the time (drag up = zoom in, sideways = scroll)
        const auto onNotes = gridArea().contains (e.getPosition());
        const auto onRuler = e.y >= rulerTop && e.y < headerHeight && e.x >= keyboardWidth;
        if (onKeyboard || (onNotes && flmods::ctrl (e.mods) && ! e.mods.isAltDown()))
        {
            beginKeyZoom (e);
            return;
        }
        if (onRuler || (onNotes && e.mods.isAltDown()))
        {
            beginTimeZoom (e);
            return;
        }

        drag = Drag::pan; // elsewhere it pans both ways, in every tool
        panStartTicks = scrollTicks;
        panStartY = scrollY;
        setMouseCursor (editorCursor (gesture::Cursor::pan));
        return;
    }

    if (onKeyboard)
    {
        if (flmods::ctrl (e.mods)) // Ctrl+click / drag: selects the notes of a key (range)
        {
            drag = Drag::keySelect;
            selectionBefore = e.mods.isShiftDown() ? selection : std::vector<int> {};
            mouseDrag (e);
            return;
        }

        if (e.mods.isRightButtonDown()) // key labels (FL 2026: right-click a key > Rename)
        {
            showKeyMenu (keyboardKeyAt (e.x, e.y));
            return;
        }

        if (e.mods.isLeftButtonDown())
        {
            drag = Drag::keyboard;
            previewOn (keyboardKeyAt (e.x, e.y), keyVelocityAt (e.x, keyboardKeyAt (e.x, e.y)));
        }
        return;
    }

    // ruler: a right press on a pattern marker opens its menu (FL's TimePanelMouseDown: the marker menu when the press
    // is on the marker lane, REA_rodada168t.md table); the Time markers items are also in the More menu (round 168g)
    if (e.y >= rulerTop && e.y < headerHeight && e.x >= keyboardWidth && e.mods.isRightButtonDown() && ! flmods::ctrl (e.mods))
        if (const auto mk = markerAtX (e.x); mk >= 0)
        {
            showPatternMarkerMenu (mk);
            return;
        }

    // ruler: Shift+drag moves the time range, as in the Playlist (FL has one handler for both: FUN_00e56bf0, its mode 2;
    // ruler::press). Ctrl+Shift+drag goes on adding a range's notes to the selected ones
    const auto rangeKeys = tools.getTool() != EditTool::zoom || ruler::seekWithAnyTool();
    const auto shiftOnRuler = e.y >= rulerTop && e.y < headerHeight && e.x >= keyboardWidth && e.mods.isLeftButtonDown() && e.mods.isShiftDown() && ! flmods::ctrl (e.mods) && rangeKeys;
    const auto hasRange = timeFrom >= 0 && timeTo > timeFrom;

    // ruler: a time-range drag selects the notes in it. FL 2026 (one ruler handler for the Piano roll and the Playlist,
    // TimePanelMouseDown 0xe56bf0, REA_rodada168t.md): Ctrl+drag, a double click held and dragged, the Select tool, or
    // a right-drag (on a Mac Cmd or Control: core/ModifierMap.h)
    if (e.y >= rulerTop && e.y < headerHeight && e.x >= keyboardWidth
        && ((e.mods.isLeftButtonDown() && (flmods::ctrl (e.mods) || e.getNumberOfClicks() >= 2 || (tools.getTool() == EditTool::lasso && ! ruler::seekWithAnyTool()) || shiftOnRuler)) // (#227: LYNX extra)
            || (e.mods.isRightButtonDown() && ! flmods::ctrl (e.mods))))
    {
        if (shiftOnRuler && hasRange)
        {
            drag = Drag::rulerMove;
            rulerAnchor = (std::int64_t) std::llround (xToTick (e.x)); // (the pointer itself: the distance snaps)
            return;
        }
        drag = Drag::rulerSelect;
        rulerAnchor = rulerTick (xToTick (e.x), ! e.mods.isAltDown());
        selectionBefore = e.mods.isShiftDown() && ! shiftOnRuler ? selection : std::vector<int> {};
        // the right button on a range: its nearer edge goes to the pointer at once and follows it (FL's mode 3, as the
        // Playlist's ruler::Action::adjust)
        rulerAdjust = e.mods.isRightButtonDown() && hasRange && rangeKeys;
        if (rulerAdjust)
        {
            const auto live = layoutstyle::current() == layoutstyle::Style::clipLaunch;
            const auto here = rulerAnchor;
            selectionBefore.clear();
            // (nearer: by the line the press goes to, as in FL; the Clip-launch layout: by the pointer itself, as its Playlist)
            rulerAnchor = ruler::adjustAnchor (timeFrom, timeTo, live ? (std::int64_t) std::llround (xToTick (e.x)) : here);
            drawTimeRange (juce::jmin (rulerAnchor, here), juce::jmax (rulerAnchor, here), live);
            repaint();
        }
        return;
    }

    // ruler: click or drag = position (FL), Alt = off the grid
    if (e.y >= rulerTop && e.y < headerHeight && e.x >= keyboardWidth && e.mods.isLeftButtonDown() && ! e.mods.isShiftDown())
    {
        drag = Drag::seek;
        rulerMark = rulerTick (xToTick (e.x), ! e.mods.isAltDown()); // (FL's paste anchor, issue #211: where the position goes)
        seekAt (e.x, ! e.mods.isAltDown());
        return;
    }

    // round 190jd: the MPE tab's ▾ "Show Lane:" button and the focused lane's name, under the key column (Live 12.4)
    if (mpeStacked && e.mods.isLeftButtonDown() && e.x < keyboardWidth && mpeFooterArea().contains (e.getPosition()))
    {
        mpeLaneMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                         .withTargetScreenArea (localAreaToGlobal (mpeFooterArea().withWidth (keyboardWidth))));
        return;
    }

    if (velocityArea().contains (e.getPosition()) && clipLaneIndex() >= 0) // round 192c: the Playlist's clip, not the channel's notes
    {
        clipLaneDown (e);
        return;
    }

    // Freeze (round 190ay): a frozen channel's notes and their lane are read-only (the keyboard, the ruler and the
    // view gestures above still work)
    if ((velocityArea().contains (e.getPosition()) || gridArea().contains (e.getPosition())) && refuseFrozenEdit())
        return;

    if (velocityArea().contains (e.getPosition()) && mpeMouseDown (e))
        return;

    if (velocityArea().contains (e.getPosition()) && eventLaneTarget())
    {
        // pattern events: drag draws one event per grid step, right-drag erases
        lastVelocityX = e.x;
        drag = e.mods.isRightButtonDown() ? Drag::eventErase : Drag::eventDraw;
        drawEvents (e.x, e.x, e.y, drag == Drag::eventErase);
        return;
    }

    if (velocityArea().contains (e.getPosition()))
    {
        const auto lane = velocityArea();
        const auto value = juce::jlimit (0.0f, 1.0f, (float) (lane.getBottom() - 2 - e.y) / (float) (lane.getHeight() - 8));
        lastVelocityX = e.x;

        if (e.mods.isAltDown() && e.mods.isLeftButtonDown()) // Alt+click resets the notes under the mouse
        {
            drag = Drag::velocity;
            applyLaneValue (e.x, laneValue (Note()), e.x); // (each property's default)
            drag = Drag::none;
            return;
        }

        laneOriginals = currentPattern (engine.getSong()).notes;

        if (e.mods.isRightButtonDown()) // right-drag draws a straight line of values
        {
            drag = Drag::velocityLine;
            laneSetValue = value;
            return;
        }

        if (e.mods.isShiftDown()) // Shift+drag: every note crossed gets the value of the press
        {
            drag = Drag::velocitySet;
            laneSetValue = value;
            applyLaneValue (e.x, value, e.x);
            return;
        }

        drag = Drag::velocity;
        applyVelocity (e.x, e.x, e.y);
        return;
    }

    if (! gridArea().contains (e.getPosition()))
        return;

    // the selection's stretch handle: drag scales the selected notes in time from the selection's start
    if (e.mods.isLeftButtonDown() && ! flmods::ctrl (e.mods) && stretchHandle().expanded (2.0f).contains (e.position))
    {
        const auto& notes = currentPattern (engine.getSong()).notes;
        dragIndices.clear();
        dragOriginals.clear();

        for (auto i : selection)
            if (i >= 0 && i < (int) notes.size() && edits (notes[(std::size_t) i]))
            {
                dragIndices.push_back (i);
                dragOriginals.push_back (notes[(std::size_t) i]);
            }

        noteedit::span (dragOriginals, stretchAnchor, stretchEnd);
        dragNote = dragIndices.empty() ? -1 : dragIndices.front();
        drag = Drag::stretch;
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        return;
    }

    bool rightEdge = false, leftEdge = false;
    const auto hit = noteAt (e.x, e.y, rightEdge, leftEdge);
    const auto tool = tools.getTool();

    // round 190jd: the MPE tab edits the pitch on the notes, as Live 12.4 (a selected note's pitch points, a click on it)
    if (mpeStacked && e.mods.isLeftButtonDown() && mpePitchMouseDown (e, hit, rightEdge || leftEdge))
        return;

    // editable ghost notes (Ctrl+Alt+V): a left press on one switches to its channel and grabs the note there
    if (hit < 0 && editGhosts && e.mods.isLeftButtonDown() && ! flmods::ctrl (e.mods))
        if (const auto ghost = ghostAt (e.x, e.y); ghost >= 0)
        {
            engine.setSelectedChannel (currentPattern (engine.getSong()).notes[(std::size_t) ghost].channel);
            if (noteAt (e.x, e.y, rightEdge, leftEdge) >= 0) // now it is one of this channel's notes
                mouseDown (e);
            return;
        }

    // Zoom tool: right-click zooms out around the point (a click zooms in, a drag zooms to the range)
    if (tool == EditTool::zoom && e.mods.isRightButtonDown() && ! flmods::ctrl (e.mods))
    {
        zoomOut (e.x);
        return;
    }

    // every tool: right click deletes (double right-click on a ghost note switches to its channel; with
    // editable ghost notes a right-click deletes the ghost note itself)
    if (e.mods.isRightButtonDown())
    {
        if (hit < 0 && editGhosts)
            if (const auto ghost = ghostAt (e.x, e.y); ghost >= 0)
            {
                setSelection ({});
                editNotes ([ghost] (Pattern& p) { noteedit::remove (p, { ghost }); });
                return;
            }

        if (hit < 0 && e.getNumberOfClicks() >= 2)
            if (const auto ghost = ghostAt (e.x, e.y); ghost >= 0)
            {
                engine.setSelectedChannel (currentPattern (engine.getSong()).notes[(std::size_t) ghost].channel);
                return;
            }

        drag = Drag::erase;
        startedOnEmpty = hit < 0;
        setSelection ({}); // indices change while deleting

        if (hit >= 0)
        {
            erasedSomething = true;
            fadeOut ({ hit }); // (issue #250)
            editNotes ([hit] (Pattern& p) { noteedit::remove (p, { hit }); });
        }
        return;
    }

    // every tool: Ctrl+press starts a selection box, on a note too (FL 2026, round 190up live check raw/f08, f09, f14, f15,
    // f18: Ctrl+click selects that note alone, Ctrl+drag from a note draws the box); with Shift the box adds to the
    // selection or takes out (f16, f17: Ctrl+Shift+click toggles the note). (LYNX before 190up: Ctrl+click toggled.)
    // (issue #273, round 190sr: with the LYNX extra, the Select tool's press on a note's edge resizes it, below)
    const auto selectResizes = hit >= 0 && gesture::selectResizesAt (tool, gesture::selectToolResizes(), rightEdge || leftEdge, e.mods.isShiftDown(), flmods::ctrl (e.mods));
    // Shift with the Draw tool (PR #384): FL's stretch / copy (below) unless the LYNX extra shiftSelectsInDraw is on
    if (flmods::ctrl (e.mods) || (tool == EditTool::lasso && ! selectResizes)
        || (hit < 0 && e.mods.isShiftDown() && tool != EditTool::brush && tool != EditTool::drumPaint && tool != EditTool::pencil)
        || (e.mods.isShiftDown() && shiftSelectsInDraw && tool == EditTool::pencil))
    {
        drag = Drag::select;
        dragNote = hit; // a click without dragging selects this note (Lasso)
        boxMode = 0;
        selectionBefore = e.mods.isShiftDown() ? selection : std::vector<int> {};
        rubberBand = {};
        setSelection (selectionBefore);
        return;
    }

    const auto snapOn = ! e.mods.isAltDown();

    switch (tool)
    {
        case EditTool::eraser:
            drag = Drag::erase;
            setSelection ({});
            if (hit >= 0)
            {
                fadeOut ({ hit }); // (issue #250)
                editNotes ([hit] (Pattern& p) { noteedit::remove (p, { hit }); });
            }
            return;

        case EditTool::mute:
            drag = Drag::muting;
            touchedNotes.clear();
            if (hit >= 0)
            {
                muteTarget = ! currentPattern (engine.getSong()).notes[(std::size_t) hit].muted;
                touchedNotes.push_back (hit);
                editNotes ([hit, m = muteTarget] (Pattern& p) { p.notes[(std::size_t) hit].muted = m; });
            }
            else
                muteTarget = true;
            return;

        case EditTool::knife:
            drag = Drag::knife;
            knifeFrom = knifeTo = e.getPosition();
            repaint();
            return;

        case EditTool::zoom:
            drag = Drag::zoomRange;
            rubberBand = {};
            return;

        case EditTool::listen:
            drag = Drag::listen;
            listenAt (e.x);
            return;

        case EditTool::pencil:
        case EditTool::brush:
        case EditTool::drumPaint:
        case EditTool::lasso:
        case EditTool::slip:
            break;
    }

    // Pencil (and Brush on an existing note): Shift+drag on a note drags a copy
    if (hit >= 0 && e.mods.isShiftDown() && ! rightEdge && ! leftEdge)
    {
        const auto sources = isSelected (hit) ? selection : notetools::groupOf (currentPattern (engine.getSong()), hit);
        const auto grabbedAt = (std::size_t) (std::find (sources.begin(), sources.end(), hit) - sources.begin());
        std::vector<int> added;

        // the copy comes out in the same order as the originals (copy sorts by start)
        std::vector<Note> ordered;
        for (auto i : sources)
            ordered.push_back (currentPattern (engine.getSong()).notes[(std::size_t) i]);

        engine.nameNextStep (undonames::Action::noteClone); // (round 190td: FL's "piano roll clone note", capture F1d)
        editNotes ([&] (Pattern& p) {
            added = noteedit::paste (p, ordered, 0);
            notetools::regroup (p, added);
        });
        setSelection (added);
        dragIndices = added;
        dragOriginals = ordered;
        lastScaleDragKeys = -1000;
        dragNote = added[grabbedAt];
        drag = Drag::move;
        grabOffset = ordered[grabbedAt].start - snap (xToTick (e.x), snapOn);
        previewEdit (ordered[grabbedAt].key, ordered[grabbedAt].velocity);
        return;
    }

    if (hit >= 0)
    {
        const auto wasSelected = isSelected (hit);

        if (! wasSelected) // a grouped note brings its group along (FL's note groups)
        {
            const auto members = notetools::groupOf (currentPattern (engine.getSong()), hit);
            setSelection (members.size() > 1 ? members : std::vector<int> {});
        }

        const auto& notes = currentPattern (engine.getSong()).notes;
        const auto& n = notes[(std::size_t) hit];
        dragNote = hit;
        dragIndices = selection.empty() ? std::vector<int> { hit } : selection;
        dragOriginals.clear();

        for (auto i : dragIndices)
            dragOriginals.push_back (notes[(std::size_t) i]);

        drag = rightEdge ? Drag::resize : leftEdge ? Drag::resizeLeft : Drag::move;
        lastScaleDragKeys = 0; // (no scale step made yet)
        // round 190mr (DE-63): FL's click-and-hold on a note (copy) or at the resize cursor between two touching notes (glue)
        if (! e.mods.isShiftDown() && ! e.mods.isAltDown() && (tool == EditTool::pencil || tool == EditTool::brush))
        {
            if (drag == Drag::move && flsettings::options().clickHold.load())
                armHold (Hold::copy, e.getScreenPosition());
            else if (drag != Drag::move && flsettings::options().clickHold.load())
            {
                const auto& pat = currentPattern (engine.getSong());
                const auto other = details190mr::touchingNeighbour (pat, hit, rightEdge);
                if (other >= 0)
                {
                    glueA = rightEdge ? hit : other;
                    glueB = rightEdge ? other : hit;
                    armHold (Hold::glue, e.getScreenPosition());
                }
            }
        }
        grabOffset = n.start - snap (xToTick (e.x), snapOn);
        lastLength = n.length;
        noteTemplate.takeFrom (n); // FL: new notes get the clicked note's properties (round 166e)
        // (issue #523: FL's PianoPanelMouseUp takes the note with the Draw, Paint, Paint drums and Slip tools: tool ids 0, 1,
        // 10, 8 of TEventEditForm's buttons; not with Select)
        adoptOnRelease = tool == EditTool::pencil || tool == EditTool::brush || tool == EditTool::drumPaint || tool == EditTool::slip;
        if (gesture::previewsGrabbedNote (rightEdge || leftEdge, wasSelected)) // FL: no sound on a resize or a selected grab
            previewEdit (n.key, n.velocity);
        return;
    }

    // new note (or the chosen chord, with the clicked note as the root)
    setSelection ({});
    createdAt = juce::Time::getMillisecondCounter();

    if (tool == EditTool::drumPaint)
    {
        drag = Drag::drumPaint;
        lastDrumCell = -1;
        lastDrumKey = -1;
        drumPaintAt (e.getPosition(), snapOn);
        return;
    }

    if (tool == EditTool::brush)
    {
        drag = Drag::paint;
        paintLength = juce::jmax<std::int64_t> (1, newNoteLength());
        const auto start = juce::jmax<std::int64_t> (0, snap (xToTick (e.x), snapOn));
        paintNoteAt (start, snapKey (yToKey (e.y)), noteedit::monophonicPaint (e.mods.isShiftDown(), monophonicPainting));
        nextPaintTick = start + paintLength;
        previewEdit (snapKey (yToKey (e.y)), noteTemplate.velocity);
        return;
    }

    Note n;
    noteTemplate.applyTo (n);
    n.start = juce::jmax<std::int64_t> (0, snap (xToTick (e.x), snapOn));
    n.length = newNoteLength();
    n.channel = engine.getSelectedChannel();
    n.slide = slideButton.getToggleState();
    n.porta = portaButton.getToggleState(); // (issue #523: FL's Porta toggle, as Slide)
    n.colour = noteColour;

    // the chord stamp's notes on the clicked key (round 190nu: or the Scale degree chord in the key of the click's region);
    // the first one leads the drag
    std::vector<Note> stamp;
    for (const auto k : stampKeys (isDegreeStamp() ? yToKey (e.y) : snapKey (yToKey (e.y)), n.start))
    {
        auto chordNote = n;
        chordNote.key = k;
        stamp.push_back (chordNote);
    }
    n.key = stamp.empty() ? snapKey (yToKey (e.y)) : stamp.front().key;
    clearDegreeGhost();

    std::vector<int> added;
    editNotes ([&] (Pattern& p) { added = noteedit::paste (p, stamp, 0); });
    stampUsed(); // (round 190zp-c: Stamp › Only one)
    dragNote = added.front(); // the root leads the drag
    dragIndices = added;
    dragOriginals = stamp;
    lastScaleDragKeys = -1000;

    if (added.size() > 1)
        setSelection (added);
    drag = Drag::move;
    // round 190mv (DE-69): FL's Draw tool "(Shift) add in stretch mode" (capture 190mv A3: Shift+press on the empty grid
    // adds the note at the snapped spot and the drag stretches its end, the start stays; plain Draw moves it)
    if (tool == EditTool::pencil && e.mods.isShiftDown())
        drag = Drag::resize;
    grabOffset = 0;
    previewEdit (n.key, n.velocity);
    holdStep = n.porta ? 2 : n.slide ? 1 : 0;
    adoptOnRelease = tool == EditTool::pencil; // (issue #523: a click-and-hold may have made it slide / porta)
    if (! e.mods.isShiftDown() && ! e.mods.isAltDown() && flsettings::options().clickHold.load())
        armHold (Hold::cycle, e.getScreenPosition()); // round 190mr (DE-63): hold = slide, porta, plain…
}

void PianoRollComponent::pressForSnapshot (juce::Point<int> at, juce::ModifierKeys mods)
{
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    mouseDown (juce::MouseEvent (source, at.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, now, at.toFloat(), now, 1, false));
    holdRingAt = at; // (off screen, the screen point of the press is not this view's)
}

void PianoRollComponent::dragForSnapshot (juce::Point<int> at, juce::ModifierKeys mods)
{
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    mouseDrag (juce::MouseEvent (source, at.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, now, at.toFloat(), now, 1, false));
}

void PianoRollComponent::releaseForSnapshot (juce::Point<int> at)
{
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    mouseUp (juce::MouseEvent (source, at.toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, now, at.toFloat(), now, 1, false));
}

void PianoRollComponent::armHold (Hold kind, juce::Point<int> screenAt, bool ring)
{
    hold = kind;
    holdDownAt = screenAt;
    holdSince = juce::Time::getMillisecondCounter();
    holdRing = ring; // (the cycle's later steps run without it)
    holdRingAt = getLocalPoint (nullptr, screenAt);
    const auto serial = ++holdSerial;
    juce::Timer::callAfterDelay (holdMs, [safe = juce::Component::SafePointer<PianoRollComponent> (this), serial] {
        if (safe != nullptr)
            safe->holdFired (serial);
    });
}

void PianoRollComponent::holdFired (int serial)
{
    if (serial != holdSerial || hold == Hold::none)
        return;
    const auto& mouse = juce::Desktop::getInstance().getMainMouseSource();
    // (a hold is a press that stays where it was: a drag, a release or another button ends it)
    if (holdReadsMouse && ! mouse.isDragging() && ! juce::ModifierKeys::currentModifiers.isLeftButtonDown())
        return void (hold = Hold::none);
    if (holdReadsMouse && (mouse.getScreenPosition().roundToInt().getDistanceFrom (holdDownAt) > 3 || juce::ModifierKeys::currentModifiers.isRightButtonDown()))
        return void (hold = Hold::none);
    const auto kind = std::exchange (hold, Hold::none);
    if (std::exchange (holdRing, false))
        repaint (holdRingArea());
    const auto& notes = currentPattern (engine.getSong()).notes;
    if (kind == Hold::copy && drag == Drag::move && ! dragIndices.empty())
    {
        // the copy is what the mouse drags from here on; the originals stay (as Shift+drag)
        std::vector<Note> ordered;
        for (auto i : dragIndices)
            if (i >= 0 && i < (int) notes.size())
                ordered.push_back (notes[(std::size_t) i]);
        const auto grabbedAt = (std::size_t) juce::jmax<std::ptrdiff_t> (0, std::find (dragIndices.begin(), dragIndices.end(), dragNote) - dragIndices.begin());
        // FL's "clone note": the clone lands one grid step later and is the one dragged from here on
        const auto step = juce::jmax<std::int64_t> (1, gridTicks());
        for (auto& n : ordered)
            n.start += step;
        std::vector<int> added;
        engine.nameNextStep (undonames::Action::noteClone); // (round 190td)
        editNotes ([&] (Pattern& p) {
            added = noteedit::paste (p, ordered, 0);
            notetools::regroup (p, added);
        });
        if (added.empty())
            return;
        setSelection (added);
        dragIndices = added;
        dragOriginals = ordered;
        lastScaleDragKeys = -1000;
        grabOffset += step;
        dragNote = added[juce::jmin (grabbedAt, added.size() - 1)];
        ui::postHint ({ tr ("Note cloned: drag it where it goes"), {}, false, false }, 1500);
        repaint();
        return;
    }
    if (kind == Hold::cycle && drag == Drag::move && ! dragIndices.empty())
    {
        holdStep = (holdStep + 1) % 3;
        editNotes ([this] (Pattern& p) {
            for (auto i : dragIndices)
                if (i >= 0 && i < (int) p.notes.size())
                    details190mr::setHoldCycle (p.notes[(std::size_t) i], holdStep);
        });
        static const char* const names[] = { TR_NOOP ("Plain note"), TR_NOOP ("Slide note"), TR_NOOP ("Porta note") };
        ui::postHint ({ tr (names[holdStep]) + "  " + tr ("(keep holding to change it)"), {}, false, false }, holdMs + 400);
        repaint();
        armHold (Hold::cycle, holdDownAt, false); // (the next step, while the button stays down)
        return;
    }
    if (kind == Hold::glue && (drag == Drag::resize || drag == Drag::resizeLeft) && glueA >= 0 && glueB >= 0)
    {
        const auto keep = juce::jmin (glueA, glueB);
        engine.nameNextStep (undonames::Action::noteGlue); // (round 190td: "piano roll glue")
        editNotes ([a = glueA, b = glueB] (Pattern& p) { noteedit::join (p, { a, b }); });
        drag = Drag::none;
        dragIndices.clear();
        dragOriginals.clear();
        dragNote = -1;
        setSelection ({ keep }); // (FL: the glued note is selected; join keeps the earlier index)
        ui::postHint ({ tr ("Notes glued"), {}, false, false }, 1500);
        repaint();
    }
}

// round 190rw (Q1, ui/DragSongWatch.h) ------------------------------------------------------------------------------
std::uint64_t PianoRollComponent::notesPrint() const
{
    const auto& song = engine.getSong();
    std::uint64_t h = 1469598103934665603ull;
    const auto mix = [&h] (std::uint64_t v) {
        h ^= v;
        h *= 1099511628211ull;
    };
    mix ((std::uint64_t) (std::int64_t) song.currentPattern);
    mix ((std::uint64_t) (std::int64_t) engine.getSelectedChannel());
    const auto& notes = currentPattern (song).notes;
    mix (notes.size());
    for (const auto& n : notes)
    {
        mix ((std::uint64_t) n.start);
        mix ((std::uint64_t) n.length);
        mix ((std::uint64_t) (std::int64_t) n.channel << 8 ^ (std::uint64_t) (std::int64_t) n.key);
    }
    return h;
}

bool PianoRollComponent::dragSurvivesSwap()
{
    if (! dragWatch.foreign (engine))
        return true;
    switch (drag)
    {
        // nothing of the song held: the view, a box, the song position, the keyboard's preview
        case Drag::none: case Drag::keyboard: case Drag::select: case Drag::zoomRange: case Drag::listen: case Drag::pan:
        case Drag::keyZoom: case Drag::timeZoom: case Drag::keySelect: case Drag::rulerSelect: case Drag::rulerMove: case Drag::seek:
        case Drag::eventPaneBar: case Drag::eventPaneAlternate:
            break;
        case Drag::clipPoint: case Drag::clipBend: // round 192c: the clip and the point are held by their places in the song's lists
            drag = Drag::none;
            edgeScroller.stop();
            edgeDragEvent.reset();
            dragWatch.disarm();
            dragAbandoned = true;
            return false;
        default:
            if (notesPrint() != dragNotesPrint) // other notes (or another pattern / channel) under the held indices
            {
                drag = Drag::none;
                dragNote = -1;
                dragIndices.clear();
                dragOriginals.clear();
                edgeScroller.stop();
                edgeDragEvent.reset();
                dragWatch.disarm();
                dragAbandoned = true;
                const auto count = (int) currentPattern (engine.getSong()).notes.size();
                std::vector<int> kept;
                for (const auto i : selection)
                    if (i >= 0 && i < count)
                        kept.push_back (i);
                setSelection (kept);
                repaint();
                return false;
            }
    }
    dragWatch.mark (engine);
    dragNotesPrint = notesPrint();
    return true;
}

void PianoRollComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (touchInput.mouseDrag (e)) // round 190pm (P23)
        return;
    // round 190rw: the song changed under the drag (not by it): go on only with the same notes
    if (dragAbandoned || ! dragSurvivesSwap())
        return;
    const struct MarkWatch
    {
        PianoRollComponent& p;
        ~MarkWatch()
        {
            if (! p.dragAbandoned && p.dragWatch.foreign (p.engine))
            {
                p.dragWatch.mark (p.engine);
                p.dragNotesPrint = p.notesPrint();
            }
        }
    } markWatch { *this };
    if (boundaryDrag >= 0) // round 190on (P10): two stacked lanes' heights
    {
        std::vector<float> weights;
        for (const auto& l : stacked)
            weights.push_back (l->spec.weight);
        weights.push_back (bottomWeight);
        stackedlanes::dragBoundary (weights, eventPaneArea().getHeight(), boundaryDrag, e.y - boundaryLastY);
        boundaryLastY = e.y;
        for (std::size_t i = 0; i < stacked.size(); ++i)
            stacked[i]->spec.weight = weights[i];
        bottomWeight = weights.back();
        resized();
        repaint (eventPaneArea().withX (0).withWidth (getWidth()));
        return;
    }
    // round 190qe (D2-PL1): past the editor's edge the view runs (feelFrame); the dragged notes, the brush and the lane
    // stroke stay at the edge meanwhile, as FL keeps them (round 190qc)
    if (! edgeLayout && (edgeScrollsX() || edgeScrollsY()))
    {
        edgeDragEvent.emplace (e); // (the real pointer: the speed comes from how far past the edge it is)
        frames.wake();
        if (drag != Drag::select)
        {
            const auto grid = gridArea();
            const auto lane = edgeOnLane() ? velocityArea() : grid;
            const auto x = edgeScrollsX() ? (float) edgescroll::clampInto (e.position.x, grid.getX(), grid.getRight()) : e.position.x;
            const auto y = edgeScrollsY() ? (float) edgescroll::clampInto (e.position.y, lane.getY(), lane.getBottom()) : e.position.y;
            if (x != e.position.x || y != e.position.y)
            {
                const juce::ScopedValueSetter<bool> layout (edgeLayout, true);
                mouseDrag (e.withNewPosition (juce::Point<float> (x, y)));
                return;
            }
        }
    }
    const auto snapOn = ! e.mods.isAltDown();
    // after the step below, the hint bar says what the gesture is doing
    const struct PostAfter
    {
        PianoRollComponent& roll;
        const juce::MouseEvent& event;
        ~PostAfter() { roll.postDragHint (event); }
    } postAfter { *this, e };

    // Round 190rb (UI monkey test, release build seed 59: "double free or corruption" after an undo during a drag): a drag
    // of notes holds their indices from the press, and a change of the song under it (Ctrl+Z while the button is down,
    // an undo from the API, another project) can leave them past the pattern's end; the edits below wrote there. Such a
    // drag ends where it is.
    if ((drag == Drag::move || drag == Drag::resize || drag == Drag::resizeLeft) && ! dragNotesValid())
    {
        drag = Drag::none;
        return;
    }

    switch (drag)
    {
        case Drag::none:
            return;

        case Drag::mpePoint: // round 190hy: the notes' MPE curves
        case Drag::mpeDraw:
        case Drag::mpeErase:
        case Drag::mpeBend:  // round 190jd: a pitch point on a note, a Velocity / Release Velocity lane
        case Drag::mpeValue:
            mpeMouseDrag (e);
            return;

        case Drag::eventPaneBar: // round 190fz: the divider follows the mouse (FL's SplitterChanging rule)
            moveEventPaneBar (e.y - eventPaneGrab);
            return;
        case Drag::eventPaneAlternate: // (swapped when the right button is released)
            return;

        case Drag::pan:
            scrollTicks = juce::jmax (0.0, panStartTicks - e.getDistanceFromDragStartX() / pixelsPerTick);
            scrollY = juce::jlimit (0, juce::jmax (0, rows.count * rowHeight - gridArea().getHeight()), panStartY - e.getDistanceFromDragStartY());
            updateScrollBars();
            repaint();
            return;

        case Drag::keyboard:
        {
            const auto key = keyboardKeyAt (e.x, e.y);
            if (key != previewKey)
                previewOn (key, keyVelocityAt (e.x, key));
            return;
        }

        case Drag::keyZoom:
        {
            // up = taller keys (Ctrl: fine); the centre of the clicked key stays where it was
            keyZoomDrag.move (e.y, flmods::ctrl (e.mods));
            rowHeight = keyZoomDrag.height (keyZoomStartRow);
            scrollY = juce::jlimit (0, juce::jmax (0, rows.count * rowHeight - gridArea().getHeight()),
                                    rowFor (keyZoomKey) * rowHeight + rowHeight / 2 - (keyZoomCentreY - headerHeight));
            updateScrollBars();
            repaint();
            return;
        }

        case Drag::timeZoom:
        {
            const auto width = (double) juce::jmax (1, gridArea().getWidth());
            timeZoomDrag.move (e.x, e.y, flmods::ctrl (e.mods));
            pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, width / timeZoomDrag.span);
            scrollTicks = juce::jmax (0.0, timeZoomDrag.centre - width * 0.5 / pixelsPerTick);
            updateScrollBars();
            repaint();
            return;
        }

        case Drag::keySelect:
        {
            const auto k0 = yToKey (e.getMouseDownY()), k1 = yToKey (e.y);
            const auto& notes = currentPattern (engine.getSong()).notes;
            auto s = selectionBefore;
            for (auto i : channelNotes())
                if (const auto k = notes[(std::size_t) i].key; k >= juce::jmin (k0, k1) && k <= juce::jmax (k0, k1))
                    s.push_back (i);
            setSelection (s);
            return;
        }

        case Drag::rulerSelect:
        {
            // issue #565: past the left end it stops at the start, and both edges go to the grid line nearest to the pointer,
            // as in FL (the Clip-launch layout: the cells the drag touches)
            const auto live = layoutstyle::current() == layoutstyle::Style::clipLaunch, cells = live && ! rulerAdjust;
            const auto here = rulerTick (xToTick (e.x), snapOn);
            const auto t0 = cells ? (double) snap (juce::jmax (0.0, xToTick (juce::jmin (e.getMouseDownX(), e.x))), snapOn)
                                  : (double) juce::jmin (rulerAnchor, here);
            const auto t1 = cells ? (double) snap (juce::jmax (0.0, xToTick (juce::jmax (e.getMouseDownX(), e.x))) + (snapOn ? (double) gridTicksIn (sectionAt (xToTick (juce::jmax (e.getMouseDownX(), e.x)))) : 0.0), snapOn)
                                  : (double) juce::jmax (rulerAnchor, here);
            rubberBand = juce::Rectangle<int>::leftTopRightBottom ((int) tickToX (t0), gridArea().getY(), (int) tickToX (t1), gridArea().getBottom());
            drawTimeRange ((std::int64_t) t0, (std::int64_t) t1, live);
            return;
        }

        case Drag::rulerMove:
        {
            const auto delta = ruler::dragBy (timeFrom, rulerAnchor, (std::int64_t) std::llround (xToTick (e.x)), snapOn ? gridTicksIn (sectionAt ((double) rulerAnchor)) : 1);
            if (delta != 0)
            {
                selectionBefore.clear();
                const auto r = ruler::moved (timeFrom, timeTo, delta);
                drawTimeRange (r.from, r.to, layoutstyle::current() == layoutstyle::Style::clipLaunch);
                repaint();
            }
            return;
        }

        case Drag::velocity:
            applyVelocity (lastVelocityX, e.x, e.y);
            lastVelocityX = e.x;
            if (liveNotes()) // (round 190mf, DL-80: Live's value in the lane header follows the drag)
                repaint (0, velocityArea().getY(), keyboardWidth, velocityArea().getHeight());
            return;

        case Drag::clipPoint:
        case Drag::clipBend:
            clipLaneDrag (e);
            return;

        case Drag::eventDraw:
        case Drag::eventErase:
            drawEvents (lastVelocityX, e.x, e.y, drag == Drag::eventErase);
            lastVelocityX = e.x;
            return;

        case Drag::velocitySet:
            applyLaneValue (e.x, laneSetValue, lastVelocityX);
            lastVelocityX = e.x;
            return;

        case Drag::velocityLine:
        {
            // from the press to the mouse: notes in between follow the line, the others keep their value
            const auto lane = velocityArea();
            const auto value = juce::jlimit (0.0f, 1.0f, (float) (lane.getBottom() - 2 - e.y) / (float) (lane.getHeight() - 8));
            const auto x0 = e.getMouseDownX(), x1 = e.x;
            const auto lo = juce::jmin (x0, x1) - 3, hi = juce::jmax (x0, x1) + 3;
            const auto targets = selectionOrAll();
            knifeFrom = { x0, juce::roundToInt ((float) lane.getBottom() - 2.0f - laneSetValue * (float) (lane.getHeight() - 8)) };
            knifeTo = e.getPosition();
            editNotes ([&] (Pattern& p) {
                for (auto i : targets)
                {
                    if ((std::size_t) i >= laneOriginals.size() || (std::size_t) i >= p.notes.size())
                        continue;
                    auto& n = p.notes[(std::size_t) i];
                    n = laneOriginals[(std::size_t) i];
                    const auto x = (int) tickToX ((double) n.start);
                    if (x >= lo && x <= hi)
                        setLaneValue (n, (float) gesture::lineValue (x0, laneSetValue, x1, value, x));
                }
                if (laneIsChance())
                    notetools::spreadGroupChance (p, targets);
            });
            repaint();
            return;
        }

        case Drag::select:
        case Drag::zoomRange:
        {
            if (e.getDistanceFromDragStart() < 3 && rubberBand.isEmpty())
                return;

            const auto area = gridArea();
            rubberBand = juce::Rectangle<int> (e.getMouseDownPosition(), e.getPosition()).getIntersection (area);

            if (drag == Drag::zoomRange)
            {
                rubberBand = rubberBand.withY (area.getY()).withHeight (area.getHeight());
                repaint();
                return;
            }

            // (round 190qe: the box's corner stays where it was pressed in the song while the view runs at an edge; the
            // notes between it and the pointer are selected, also the ones scrolled out of view)
            const juce::Point<int> corner ((int) juce::jlimit (-1.0e6, 1.0e6, std::round (tickToX (dragDownTick))), dragDownContentY - scrollY);
            const auto box = juce::Rectangle<int> (corner, e.getPosition());
            rubberBand = box.getIntersection (area);
            const auto t0 = juce::jmin (dragDownTick, xToTick (e.x)), t1 = juce::jmax (dragDownTick, xToTick (e.x));
            const auto kTop = yToKey (box.getY()), kBottom = yToKey (box.getBottom());
            const auto& notes = currentPattern (engine.getSong()).notes;
            auto s = selectionBefore;
            std::vector<int> inBox;

            for (auto i : channelNotes())
            {
                const auto& n = notes[(std::size_t) i];

                if ((double) (n.start + n.length) > t0 && (double) n.start < t1 && n.key <= kTop && n.key >= kBottom)
                    inBox.push_back (i);
            }

            // FL 2026 (round 190up, raw/g03, g07, h1, h2): with Shift the box takes its notes out of the selection when
            // the first note it took in was selected, else adds them; the LYNX extra shiftSelectsInDraw only adds
            const auto onlyAdds = shiftSelectsInDraw && downMods.isShiftDown() && ! flmods::ctrl (downMods);
            if (boxMode == 0 && ! inBox.empty())
                boxMode = ! onlyAdds && std::find (selectionBefore.begin(), selectionBefore.end(), inBox.front()) != selectionBefore.end() ? -1 : 1;
            for (auto i : inBox)
                if (boxMode < 0)
                    s.erase (std::remove (s.begin(), s.end(), i), s.end());
                else if (std::find (s.begin(), s.end(), i) == s.end())
                    s.push_back (i);

            setSelection (s);
            return;
        }

        case Drag::erase:
        {
            // right press-and-hold on empty grid, then drag: a temporary Knife
            if (e.mods.isRightButtonDown() && startedOnEmpty && ! erasedSomething && ! holdExpired)
            {
                if (e.getLengthOfMousePress() >= 350)
                {
                    drag = Drag::knife;
                    knifeFrom = e.getMouseDownPosition();
                    knifeTo = e.getPosition();
                    repaint();
                    return;
                }

                if (e.getDistanceFromDragStart() > 3)
                    holdExpired = true; // moved right away: it is an erase stroke
            }

            bool edge = false;
            const auto hit = noteAt (e.x, e.y, edge);

            if (hit >= 0)
            {
                erasedSomething = true;
                fadeOut ({ hit }); // (issue #250)
                editNotes ([hit] (Pattern& p) { noteedit::remove (p, { hit }); });
            }
            return;
        }

        case Drag::muting:
        {
            bool edge = false;
            const auto hit = noteAt (e.x, e.y, edge);

            if (hit >= 0 && std::find (touchedNotes.begin(), touchedNotes.end(), hit) == touchedNotes.end())
            {
                touchedNotes.push_back (hit);
                editNotes ([hit, m = muteTarget] (Pattern& p) { p.notes[(std::size_t) hit].muted = m; });
            }
            return;
        }

        case Drag::knife:
            // round 190ta (the 0.1.33 REA gap-hunt; FL 25.1 change log #19235 "Slice tool is now vertical in the playlist and the
            // piano roll, unless Shift is held", FL's Help/WhatsNew.htm; the Playlist since round 190st): a straight cut
            // down from the press, slanted with Shift
            knifeTo = e.mods.isShiftDown() ? e.getPosition() : juce::Point<int> (knifeFrom.x, e.y);
            repaint();
            return;

        case Drag::listen:
            listenAt (e.x);
            return;

        case Drag::seek:
            seekAt (e.x, snapOn);
            rulerMark = rulerTick (xToTick (e.x), snapOn);
            return;

        case Drag::drumPaint:
            drumPaintAt (e.getPosition(), snapOn);
            return;

        case Drag::stretch:
        {
            if (dragOriginals.empty() || stretchEnd <= stretchAnchor)
                return;

            // the new end of the selection: on the grid (the nearest line), or free with Alt
            const auto minimum = snapOn ? juce::jmax<std::int64_t> (1, gridTicksIn (sectionAt (xToTick (e.x)))) : (std::int64_t) 10;
            auto end = snapOn ? snap (halfOn (xToTick (e.x), true), true) : (std::int64_t) xToTick (e.x);
            end = juce::jmax (stretchAnchor + minimum, end);
            const auto stretched = polish::stretchNotes (dragOriginals, stretchAnchor, stretchEnd, end);

            editNotes ([this, &stretched] (Pattern& p) {
                for (std::size_t j = 0; j < dragIndices.size() && j < stretched.size(); ++j)
                    if ((std::size_t) dragIndices[j] < p.notes.size())
                        p.notes[(std::size_t) dragIndices[j]] = stretched[j];
            });
            repaint();
            return;
        }

        case Drag::paint:
        {
            // lays notes to the right, one per default length, at the pitch under the mouse
            const auto tick = snap (xToTick (e.x), snapOn);
            for (int guard = 0; tick >= nextPaintTick && guard < 64; ++guard)
            {
                paintNoteAt (nextPaintTick, snapKey (yToKey (e.y)), noteedit::monophonicPaint (e.mods.isShiftDown(), monophonicPainting));
                nextPaintTick += paintLength;
            }

            if (snapKey (yToKey (e.y)) != previewKey)
                previewEdit (snapKey (yToKey (e.y)), noteTemplate.velocity);
            return;
        }

        case Drag::move:
        {
            const auto& grabbed = dragOriginals[(std::size_t) (std::find (dragIndices.begin(), dragIndices.end(), dragNote) - dragIndices.begin())];
            auto deltaTicks = juce::jmax<std::int64_t> (0, snap (xToTick (e.x), snapOn) + grabOffset) - grabbed.start;
            auto deltaKeys = snapKey (yToKey (e.y)) - grabbed.key;
            auto rawKeys = yToKey (e.y) - grabbed.key; // (the mouse's own row, before any snap)

            // locks: Shift pressed after the click keeps the pitch, Ctrl keeps the time
            if (e.mods.isShiftDown() && ! downMods.isShiftDown())
                deltaKeys = rawKeys = 0;
            if (flmods::ctrl (e.mods) && ! flmods::ctrl (downMods))
                deltaTicks = 0;

            const auto& current = currentPattern (engine.getSong()).notes[(std::size_t) dragNote];
            // snap to scale (core/ScaleSnap.h, round 190an): the grabbed note follows the mouse onto the scale and the
            // whole group moves that many scale steps; on the note's own row the pitch is left alone, also off the scale
            const auto scale = snapScale();
            const auto onScale = scale.active() && ! folded();
            const auto scaleSteps = onScale ? scalesnap::dragSteps (scale, grabbed.key, grabbed.key + rawKeys) : 0;

            if (current.start == grabbed.start + deltaTicks
                && (onScale ? scaleSteps == lastScaleDragKeys : current.key == grabbed.key + deltaKeys))
                return;
            lastScaleDragKeys = scaleSteps;

            const auto oldKey = current.key;

            // from the original positions: the group keeps its shape even when hitting the limits
            // folded to the scale (round 166d): the notes move by rows (scale degrees), so they stay on shown keys
            const auto deltaRows = folded() ? rowFor (grabbed.key) - rowFor (grabbed.key + deltaKeys) : 0;
            editNotes ([this, &deltaTicks, &deltaKeys, scale, scaleSteps, onScale, deltaRows] (Pattern& p) {
                for (std::size_t j = 0; j < dragIndices.size(); ++j)
                    p.notes[(std::size_t) dragIndices[j]] = dragOriginals[j];

                if (folded())
                {
                    auto noKeys = 0;
                    noteedit::move (p, dragIndices, deltaTicks, noKeys);
                    if (deltaRows != 0)
                        for (std::size_t j = 0; j < dragIndices.size(); ++j)
                            p.notes[(std::size_t) dragIndices[j]].key = rows.step (dragOriginals[j].key, deltaRows);
                    return;
                }
                if (! onScale)
                {
                    noteedit::move (p, dragIndices, deltaTicks, deltaKeys);
                    return;
                }
                // snap to scale: the time moves as a group, the pitch by scale steps (a chord stays a chord of the scale)
                auto noKeys = 0;
                noteedit::move (p, dragIndices, deltaTicks, noKeys);
                scalesnap::moveBySteps (p, dragIndices, scaleSteps, scale);
            });

            const auto& moved = currentPattern (engine.getSong()).notes[(std::size_t) dragNote];

            if (moved.key != oldKey)
                previewEdit (moved.key, moved.velocity);
            return;
        }

        case Drag::resize:
        {
            const auto& grabbed = dragOriginals[(std::size_t) (std::find (dragIndices.begin(), dragIndices.end(), dragNote) - dragIndices.begin())];
            const auto minimum = snapOn ? gridTicksIn (sectionAt (xToTick (e.x))) : (std::int64_t) 10;
            const auto end = snapOn ? snap (halfOn (xToTick (e.x), true), true) : (std::int64_t) xToTick (e.x);
            const auto delta = juce::jmax (minimum, end - grabbed.start) - grabbed.length;

            if (currentPattern (engine.getSong()).notes[(std::size_t) dragNote].length == grabbed.length + delta)
                return;

            lastLength = grabbed.length + delta;
            editNotes ([this, delta, minimum] (Pattern& p) {
                for (std::size_t j = 0; j < dragIndices.size(); ++j)
                    p.notes[(std::size_t) dragIndices[j]].length = juce::jmax (minimum, dragOriginals[j].length + delta);
            });
            return;
        }

        case Drag::resizeLeft:
        {
            // the start moves, the end stays (selected notes together)
            const auto& grabbed = dragOriginals[(std::size_t) (std::find (dragIndices.begin(), dragIndices.end(), dragNote) - dragIndices.begin())];
            const auto minimum = snapOn ? gridTicksIn (sectionAt (xToTick (e.x))) : (std::int64_t) 10;
            auto delta = juce::jmax<std::int64_t> (0, snap (halfOn (xToTick (e.x), snapOn), snapOn)) - grabbed.start;

            for (const auto& o : dragOriginals)
                delta = juce::jlimit (-o.start, o.length - juce::jmin (minimum, o.length), delta);

            if (currentPattern (engine.getSong()).notes[(std::size_t) dragNote].start == grabbed.start + delta)
                return;

            editNotes ([this, delta] (Pattern& p) {
                for (std::size_t j = 0; j < dragIndices.size(); ++j)
                {
                    auto& n = p.notes[(std::size_t) dragIndices[j]];
                    n.start = dragOriginals[j].start + delta;
                    n.length = dragOriginals[j].length - delta;
                }
            });
            lastLength = grabbed.length - delta;
            return;
        }
    }
}

void PianoRollComponent::postDragHint (const juce::MouseEvent& e)
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto count = juce::String ((int) std::max<std::size_t> (1, dragIndices.size()));
    auto steps = [] (std::int64_t ticks) {
        const auto value = (double) ticks / ticksPerStep;
        return (value > 0 ? "+" : "") + juce::String (value, std::abs (value - std::round (value)) < 1e-9 ? 0 : 2);
    };
    const auto rangeText = [this] {
        const auto& song = engine.getSong();
        return timeFrom < 0 ? juce::String() : juce::String (readout::position (song, (double) timeFrom, false)) + " - " + juce::String (readout::position (song, (double) timeTo, false));
    };
    ui::Hint hint;

    switch (drag)
    {
        case Drag::move:
        {
            const auto at = (std::size_t) (std::find (dragIndices.begin(), dragIndices.end(), dragNote) - dragIndices.begin());
            if (dragNote < 0 || dragNote >= (int) notes.size() || at >= dragOriginals.size())
                return;
            const auto& now = notes[(std::size_t) dragNote];
            const auto& was = dragOriginals[at];
            hint.text = tr ("Moving {0} note(s): then [Shift] keeps the pitch  [Ctrl] keeps the time  [Alt] no snap", { count });
            hint.value = keyName (now.key) + "  " + juce::String (now.key - was.key >= 0 ? "+" : "") + juce::String (now.key - was.key) + " st  "
                         + steps (now.start - was.start) + " " + tr ("steps");
            break;
        }
        case Drag::resize:
        case Drag::resizeLeft:
            if (dragNote < 0 || dragNote >= (int) notes.size())
                return;
            hint.text = tr ("Resizing {0} note(s)  [Alt] no snap", { count });
            hint.value = juce::String ((double) notes[(std::size_t) dragNote].length / ticksPerStep, 2) + " " + tr ("steps");
            break;
        case Drag::clipPoint:
        case Drag::clipBend: // round 192c
            hint = clipLaneHint (e.getPosition());
            hint.text = clipLaneTitle (clipLaneView());
            if (drag == Drag::clipBend)
                hint.value = tr ("Tension: {0}", { juce::String (juce::roundToInt (-automationPointMemory().tension * 100.0f)) + "%" }); // (FL's sign)
            break;
        case Drag::eventDraw:
        case Drag::eventErase:
        {
            const auto lane = velocityArea();
            const auto value = juce::jlimit (0.0f, 1.0f, (float) (lane.getBottom() - 2 - e.y) / (float) (lane.getHeight() - 8));
            hint.text = drag == Drag::eventErase ? tr ("Deleting events") : tr ("Drawing events: {0}", { laneName() });
            const auto target = eventLaneTarget();
            hint.value = target && target->kind == AutomationTargetKind::tempo ? juce::String (tempoFromValue (value), 3) + " BPM" // (issue #86: as FL's hint)
                                                                               : juce::String (juce::roundToInt (value * 100.0f)) + "%";
            break;
        }
        case Drag::mpePoint:
        case Drag::mpeDraw:
        case Drag::mpeErase:
        {
            juce::Rectangle<int> area;
            const auto id = mpeDragLane;
            mpeLaneAt ({ lastMpeX, lastMpeY }, &area);
            hint.text = drag == Drag::mpeErase ? tr ("Erasing the curve's points") : drag == Drag::mpePoint ? tr ("Moving the curve's point")
                                                                                                         : tr ("Drawing the note's curve");
            if (drag != Drag::mpeErase && ! area.isEmpty())
            {
                const auto norm = juce::jlimit (0.0f, 1.0f, (float) (area.getBottom() - 2 - lastMpeY) / (float) juce::jmax (1, area.getHeight() - 8));
                const auto v = mpeValue (id, norm, mpeDragRange);
                hint.value = id == laneMpePitch ? tr ("{0} st", { juce::String (v / 100.0f, 2) })
                                                : juce::String (juce::roundToInt (id == laneMpeSlide ? (float) mpe::timbreOfModX (v) : v * 127.0f));
            }
            break;
        }
        case Drag::mpeBend: // round 190jd: Live's tooltip on a pitch point ("0 st")
        {
            const auto& notes = currentPattern (engine.getSong()).notes;
            hint.text = tr ("Bending the note's pitch  [Shift] fine");
            if (mpeDragNote >= 0 && mpeDragNote < (int) notes.size() && notes[(std::size_t) mpeDragNote].curves.has())
            {
                const auto& points = notes[(std::size_t) mpeDragNote].curves->lane (NoteCurveLane::pitch);
                if (mpeDragPoint >= 0 && mpeDragPoint < (int) points.size())
                {
                    const auto st = points[(std::size_t) mpeDragPoint].value / 100.0f;
                    hint.value = tr ("{0} st", { std::abs (st - std::round (st)) < 0.001f ? juce::String (juce::roundToInt (st)) : juce::String (st, 2) });
                }
            }
            break;
        }
        case Drag::mpeValue:
        {
            const auto& notes = currentPattern (engine.getSong()).notes;
            hint.text = tr ("Setting {0}", { mpeDragLane == laneRelease ? tr ("Release Velocity") : tr ("Velocity") });
            if (mpeDragNote >= 0 && mpeDragNote < (int) notes.size())
                hint.value = juce::String (juce::roundToInt (mpeValueLaneValue (mpeDragLane, notes[(std::size_t) mpeDragNote]) * 127.0f));
            break;
        }
        case Drag::velocity:
        case Drag::velocitySet:
        case Drag::velocityLine:
        {
            const auto lane = velocityArea();
            const auto value = drag == Drag::velocitySet ? laneSetValue
                                                         : juce::jlimit (0.0f, 1.0f, (float) (lane.getBottom() - 2 - e.y) / (float) (lane.getHeight() - 8));
            hint.text = tr ("Setting {0}", { laneName() });
            hint.value = laneValueText (value);
            if (hint.value.isEmpty())
                hint.value = juce::String (juce::roundToInt (value * 100.0f)) + "%";
            break;
        }
        case Drag::select:
        case Drag::keySelect:
        case Drag::rulerSelect:
            if (drag == Drag::rulerSelect && rulerAdjust)
            {
                hint.text = tr ("Time selection  [Alt] no snap"); // (as in the Playlist)
                hint.value = rangeText();
                break;
            }
            // round 190up: FL's Shift box adds or takes out, as its first note was (the LYNX extra shiftSelectsInDraw only adds)
            hint.text = drag == Drag::select && ! shiftSelectsInDraw ? tr ("Selecting  [Shift] adds notes or takes them out (the first one decides)")
                                                                     : tr ("Selecting  [Shift] adds to the selection");
            hint.value = tr ("{0} selected", { juce::String ((int) selection.size()) });
            break;
        case Drag::rulerMove:
            hint.text = tr ("Moving the time selection  [Alt] no snap"); // (as in the Playlist)
            hint.value = rangeText();
            break;
        case Drag::erase: hint.text = tr ("Deleting what the mouse crosses"); break;
        case Drag::muting: hint.text = tr ("Muting / unmuting what the mouse crosses"); break;
        case Drag::knife: hint.text = tr ("Cutting along the line  [Alt] no snap"); break;
        case Drag::paint: hint.text = tr ("Painting notes  [Alt] no snap"); break;
        case Drag::drumPaint: hint.text = tr ("Drum brush: one hit per grid cell, on the key under the mouse  [Alt] no snap"); break;
        case Drag::stretch:
        {
            std::int64_t from = 0, to = 0;
            std::vector<Note> now;
            for (auto i : dragIndices)
                if (i >= 0 && i < (int) notes.size())
                    now.push_back (notes[(std::size_t) i]);
            noteedit::span (now, from, to);
            hint.text = tr ("Stretching {0} note(s) in time  [Alt] no snap", { count });
            hint.value = "x" + juce::String ((double) (to - stretchAnchor) / (double) juce::jmax<std::int64_t> (1, stretchEnd - stretchAnchor), 2);
            break;
        }
        case Drag::keyZoom: hint.text = tr ("Key height"); hint.value = tr ("Zoom level {0}", { juce::String (gesture::zoomLevel (rowHeight)) }) + "  " + juce::String (rowHeight) + " px"; break;
        case Drag::timeZoom: hint.text = tr ("Zooming: drag up = closer, sideways = scroll  [Ctrl] zoom only"); break;
        case Drag::keyboard:
            hint.text = tr ("Hearing the key: further right on a key = louder");
            hint.value = keyName (previewKey) + "  " + tr ("vel {0}", { juce::String (juce::roundToInt (keyVelocityAt (e.x, previewKey) * 127.0f)) });
            break;
        case Drag::pan:
        case Drag::seek: hint.text = tr ("Position  [Alt] no snap"); break;
        case Drag::listen:
        case Drag::zoomRange:
        case Drag::eventPaneBar:       // (eventPaneChanged posts the percentage)
        case Drag::eventPaneAlternate:
        case Drag::none: return;
    }

    ui::postHint (hint);
}

void PianoRollComponent::mouseUp (const juce::MouseEvent& e)
{
    if (touchInput.mouseUp (e)) // round 190pm (P23)
        return;
    const AudioEngine::UndoGesture undoGesture (engine, AudioEngine::UndoGesture::end); // (closes when mouseUp returns)
    // round 190rw: a drag the song changed under (see mouseDrag) ends here with no write
    if (dragAbandoned || ! dragSurvivesSwap())
    {
        dragAbandoned = false;
        dragWatch.disarm();
        return;
    }
    dragWatch.disarm();
    // round 190qe: the release ends the edge scroll; a click that replaced or cleared the selection leaves the old one
    // for "Restore selection" (D2-PL9)
    edgeScroller.stop();
    edgeDragEvent.reset();
    struct RememberSelection
    {
        PianoRollComponent& p;
        ~RememberSelection()
        {
            if (p.engine.getPublishCount() == p.followEditStamp) // (a click that only selected: an edit keeps its selection)
                p.selectionHistory.changed (p.selectionAtPress, p.noteKeys (p.selection));
        }
    } const rememberSelection { *this };
    if (boundaryDrag >= 0) // round 190on (P10): the heights are kept
    {
        boundaryDrag = -1;
        saveStackedLanes();
        return;
    }
    hold = Hold::none; // (round 190mr: a pending click-and-hold ends with the press)
    ++holdSerial;
    if (std::exchange (holdRing, false))
        repaint (holdRingArea());
    EditorGlobals::get().pauseFollowIfEdited (EditorGlobals::FollowView::pianoRoll, followEditStamp, engine.getPublishCount()); // (round 190im, R15)
    ui::clearPostedHint();
    if (drag == Drag::eventPaneBar) // round 190fz: remembered once the drag ends
        saveEventPaneState();
    if (drag == Drag::eventPaneAlternate)
    {
        drag = Drag::none;
        toggleEventPaneAlternate();
    }
    if (drag == Drag::knife)
        cutWithKnife (knifeFrom, knifeTo, ! e.mods.isAltDown());

    if (drag == Drag::zoomRange)
    {
        if (rubberBand.getWidth() > 4)
            zoomToTicks (xToTick (rubberBand.getX()), xToTick (rubberBand.getRight()));
        else
            zoomIn (e.x); // a click zooms in around the point (right-click zooms out)
    }

    if (drag == Drag::select && rubberBand.isEmpty() && dragNote >= 0)
    {
        // A click on a note selects it; with Shift it adds the note to the selection or takes it out, as FL 2026 does
        // (round 190up, raw/f05, f06; Ctrl+Shift+click too, f16, f17). PR #384: with the LYNX extra shiftSelectsInDraw,
        // Shift+click only adds (on a selected chord a Shift+click no longer takes the note out); Ctrl+Shift+click toggles.
        auto s = selectionBefore;
        const auto onlyAdds = shiftSelectsInDraw && downMods.isShiftDown() && ! flmods::ctrl (downMods);
        if (auto it = std::find (s.begin(), s.end(), dragNote); it == s.end())
            s.push_back (dragNote);
        else if (! onlyAdds)
            s.erase (it);
        setSelection (s);
    }

    // issue #213 (round 190mq): a double click (or a Ctrl+click) on the ruler released in place clears the time
    // selection, as the Playlist's ruler does; FL 2026 also deselects the notes (capture f30 / f31) and drops the paste
    // anchor (issue #211)
    if (drag == Drag::rulerSelect && downMods.isLeftButtonDown() && e.getDistanceFromDragStart() < 3)
    {
        setTimeSelection (-1, -1);
        rulerMark = -1;
        if (! downMods.isShiftDown())
            setSelection ({});
    }

    if (drag == Drag::rulerSelect || drag == Drag::rulerMove)
        playTimeSelection (true);

    if (drag == Drag::listen)
        stopListening();

    // issue #523 (round 190zs-B): FL's PianoPanelMouseUp (0xe67110): after a press on a note (or a new note) with the Draw /
    // Paint (drums) / Slip tool, the Slide and Porta toggles and the note colour become the note's, so the next notes match
    if (std::exchange (adoptOnRelease, false) && (drag == Drag::move || drag == Drag::resize || drag == Drag::resizeLeft))
        if (const auto& notes = currentPattern (engine.getSong()).notes; dragNote >= 0 && dragNote < (int) notes.size())
            adoptNoteProperties (notes[(std::size_t) dragNote]);

    if (drag == Drag::move || drag == Drag::resize || drag == Drag::resizeLeft || drag == Drag::paint || drag == Drag::drumPaint
        || drag == Drag::stretch)
        sortNotes();

    previewOff();
    drag = Drag::none;
    dragNote = -1;
    dragIndices.clear();
    dragOriginals.clear();
    touchedNotes.clear();
    laneOriginals.clear();
    rubberBand = {};
    hover = {};
    heldLane = -1; // (round 190on: the gesture's stacked lane ends with it)
    enterLane (-1);
    updateHover (e.getPosition(), e.mods); // the cursor of what is under the mouse now
    repaint();
}

void PianoRollComponent::mouseMove (const juce::MouseEvent& e)
{
    if (const auto over = zoomWheelArea().contains (e.getPosition()); over != zoomWheelHover)
    {
        zoomWheelHover = over;
        repaint (zoomWheelArea());
    }
    if (mpeStacked) // round 190jd: the value ghost point on a lane's line
        updateMpeGhost (e.getPosition());
    updateHover (e.getPosition(), e.mods);
    updateDegreeGhost (e.getPosition()); // (round 190nu: nothing unless the Scale degree chord is the stamp)
    feedMagicLasso (e.getPosition(), false); // (round 190mp, DE-71: nothing while the option is off)
    if (const auto inLane = velocityArea().contains (e.getPosition()); liveNotes() && inLane != liveLaneHover) // (round 190mf, DL-80)
    {
        liveLaneHover = inLane;
        repaint (0, velocityArea().getY(), getWidth(), velocityArea().getHeight());
    }
    if (laneBoundaryAt (e.getPosition()) >= 0) // round 190on (P10): the line between two stacked lanes
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void PianoRollComponent::mouseExit (const juce::MouseEvent&)
{
    lastMouse = { -1, -1 };
    if (std::exchange (zoomWheelHover, false))
        repaint (zoomWheelArea());
    if (mpeGhost.x >= 0.0f)
        updateMpeGhost ({ -1, -1 });
    clearDegreeGhost();

    if (! (hover == Hover {}))
    {
        hover = {};
        repaint();
    }
}

void PianoRollComponent::modifierKeysChanged (const juce::ModifierKeys& mods)
{
    // Ctrl / Shift / Alt change what a click would do: the cursor follows without moving the mouse
    if (drag == Drag::none && lastMouse.x >= 0)
        updateCursor (mods);
}

PianoRollComponent::Hover PianoRollComponent::hoverAt (juce::Point<int> p) const
{
    Hover h;

    if (p.x < keyboardWidth && p.y >= headerHeight && p.y < gridArea().getBottom())
    {
        h.key = keyboardKeyAt (p.x, p.y);
        return h;
    }

    if (velocityArea().contains (p))
    {
        // the stem nearest to the mouse (within a few pixels)
        const auto& notes = currentPattern (engine.getSong()).notes;
        auto best = 5.0;
        for (auto i : channelNotes())
            if (const auto d = std::abs (tickToX ((double) notes[(std::size_t) i].start) - p.x); d < best)
            {
                best = d;
                h.note = i;
            }
        return h;
    }

    if (! gridArea().contains (p))
        return h;

    h.key = yToKey (p.y);

    if (stretchHandle().expanded (2.0f).contains (p.toFloat()))
    {
        h.stretch = true;
        return h;
    }

    const auto& notes = currentPattern (engine.getSong()).notes;
    gesture::EdgeRules rules;
    rules.allowLeft = resizeFromLeft();

    // back to front: the note drawn on top wins
    for (int i = (int) notes.size() - 1; i >= 0; --i)
    {
        const auto& n = notes[(std::size_t) i];

        if (! edits (n) || n.key != h.key)
            continue;

        if (nolength::is (n)) // (FL's pill: its 7 px, the body alone)
        {
            if (noteRect (n).contains (p.toFloat()))
            {
                h.note = i;
                h.zone = gesture::Zone::body;
                return h;
            }
            continue;
        }
        if (const auto zone = gesture::zoneAt (p.x, tickToX ((double) n.start), tickToX ((double) (n.start + n.length)), rules);
            zone != gesture::Zone::outside)
        {
            h.note = i;
            h.zone = zone;
            return h;
        }
    }

    h.ghost = ghostAt (p.x, p.y);
    return h;
}

gesture::Target PianoRollComponent::targetAt (const Hover& h) const
{
    return h.note >= 0 ? gesture::targetFor (h.zone) : gesture::Target::empty;
}

gesture::Action PianoRollComponent::leftActionFor (const Hover& h, juce::ModifierKeys mods) const
{
    const gesture::Mods m { mods.isShiftDown(), flmods::ctrl (mods), mods.isAltDown() };
    const auto tool = tools.getTool();
    const auto target = targetAt (h);
    // round 190up: Ctrl+press on a note starts a box too (FL: Ctrl+click selects the note alone; Ctrl+Shift+click toggles)
    if (m.ctrl && ! m.shift && target != gesture::Target::empty)
        return gesture::Action::boxSelect;
    // the Draw tool's Shift (round 190mv DE-69: FL adds in stretch mode; PR #384's LYNX extra: selects)
    if (tool == EditTool::pencil && m.shift && ! m.ctrl)
    {
        if (shiftSelectsInDraw)
            return gesture::Action::boxSelect;
        if (target == gesture::Target::empty)
            return gesture::Action::create;
    }
    return gesture::leftAction (tool, target, m, false);
}

void PianoRollComponent::updateHover (juce::Point<int> p, juce::ModifierKeys mods)
{
    const LaneScope laneScope (*this, heldLane >= 0 ? heldLane : stackedLaneAt (p)); // (round 190on: the stacked lane under the mouse)
    lastMouse = p;
    const auto h = hoverAt (p);

    if (! (h == hover))
    {
        // repaint only what changed: the old and new note rows, the keyboard, the lane
        auto dirty = [this] (const Hover& o) {
            if (o.key >= 0)
                repaint (0, keyToY (o.key) - 1, getWidth(), rowHeight + 2);
            const auto& notes = currentPattern (engine.getSong()).notes;
            for (auto i : { o.note, o.ghost })
                if (i >= 0 && i < (int) notes.size())
                {
                    repaint (0, keyToY (notes[(std::size_t) i].key) - 1, getWidth(), rowHeight + 2);
                    repaint (velocityArea());
                }
        };
        dirty (hover);
        hover = h;
        dirty (hover);
    }

    if (drag == Drag::none)
        updateCursor (mods);
}

void PianoRollComponent::updateCursor (juce::ModifierKeys mods)
{
    const auto p = lastMouse;
    auto cursor = gesture::Cursor::normal;

    if (eventPaneBarArea().contains (p)) // the event editor's divider (FL: crVSplit)
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        return;
    }

    if (p.x < keyboardWidth && p.y >= headerHeight && p.y < gridArea().getBottom())
        cursor = flmods::ctrl (mods) ? gesture::Cursor::select : gesture::Cursor::point;
    else if (velocityArea().contains (p))
        cursor = mpeStacked && ! drawmode::isOn() ? gesture::Cursor::point : gesture::Cursor::draw; // (round 190jd: Live's pointer)
    else if (gridArea().contains (p) && hover.stretch && ! flmods::ctrl (mods))
        cursor = gesture::Cursor::resizeH;
    else if (gridArea().contains (p) && editGhosts && hover.note < 0 && hover.ghost >= 0 && ! flmods::ctrl (mods))
        cursor = gesture::Cursor::move;
    else if (gridArea().contains (p))
    {
        const auto tool = tools.getTool();
        cursor = gesture::cursorFor (leftActionFor (hover, mods), tool);
    }
    else if (p.y >= rulerTop && p.y < headerHeight && p.x >= keyboardWidth && flmods::ctrl (mods))
        cursor = gesture::Cursor::select;
    else if (p.y >= rulerTop && p.y < headerHeight && p.x >= keyboardWidth) // round 190tb (capture B1): FL's ruler shows the hand
        cursor = gesture::Cursor::point;
    else if (zoomWheelArea().contains (p))
        cursor = gesture::Cursor::resizeV; // (FL: crSizeNS)

    setMouseCursor (editorCursor (cursor));
}

ui::Hint PianoRollComponent::hintAt (juce::Point<int> p)
{
    ui::Hint hint;
    const auto mods = juce::ModifierKeys::currentModifiers;
    const auto& song = engine.getSong();
    const auto& notes = currentPattern (song).notes;
    if (zoomWheelArea().contains (p))
    {
        hint.text = tr ("Key height: drag up / down or turn the wheel  [Ctrl] fine");
        hint.value = tr ("Zoom level {0}", { juce::String (gesture::zoomLevel (rowHeight)) });
        return hint;
    }
    if (eventPaneBarArea().contains (p)) // round 190fz: FL's hint is "Right-click / shift+enter for alternate size"
    {
        hint.text = tr ("Event editor size: drag  [RMB] or [Shift][Enter] alternate size  [MMB] default size");
        hint.value = juce::String (evpane::percentOf (eventPaneState().aspect)) + "%";
        return hint;
    }
    const auto h = hoverAt (p);
    auto noteValue = [&] (int i) {
        const auto& n = notes[(std::size_t) i];
        return keyName (n.key) + "  " + juce::String (juce::roundToInt (n.velocity * 100.0f)) + "%";
    };
    // round 190tb (capture B1): FL's hint bar readouts, "1:01:00 for 1:00:00  B3 / 47" on a note and "2:10:19  G4 / 55" on
    // the grid (the position under the mouse, the key and its number); LYNX keeps the note's velocity after them
    auto noteReadout = [&] (int i) {
        const auto& n = notes[(std::size_t) i];
        return tr ("{0} for {1}", { juce::String (readout::position (song, (double) n.start, false, &currentPattern (song).markers)), juce::String (readout::length (song, (double) n.length)) })
               + "  " + juce::String (readout::key (keyName (n.key).toStdString(), n.key)) + "  " + juce::String (juce::roundToInt (n.velocity * 100.0f)) + "%";
    };
    const auto at = juce::String (readout::position (song, juce::jmax (0.0, xToTick (p.x)), false, &currentPattern (song).markers));

    if (p.x < keyboardWidth && p.y >= headerHeight && p.y < gridArea().getBottom())
    {
        hint.text = tr ("Keyboard: [LMB] hear the key (further right = louder)  [Ctrl][LMB] select its notes  [MMB] drag: taller / shorter keys");
        hint.value = juce::String (readout::key (keyName (h.key).toStdString(), h.key)) + "  " + tr ("vel {0}", { juce::String (juce::roundToInt (keyVelocityAt (p.x, h.key) * 127.0f)) });
        return hint;
    }

    if (mpeStacked && p.x < keyboardWidth && mpeFooterArea().contains (p))
    {
        hint.text = tr ("Show Lane:") + " " + tr ("Slide") + ", " + tr ("Pressure") + ", " + tr ("Velocity") + ", " + tr ("Release Velocity");
        return hint;
    }
    if (mpeStacked && velocityArea().contains (p) && ! isMpeLane (mpeLaneAt (p)))
    {
        hint.text = tr ("{0} lane: [LMB] drag sets the note under the mouse", { mpeLaneAt (p) == laneRelease ? tr ("Release Velocity") : tr ("Velocity") });
        if (const auto note = mpeNoteAt (p.x); note >= 0)
            hint.value = noteValue (note);
        return hint;
    }
    if (mpeStacked && velocityArea().contains (p) && mpeLaneAt (p) != 0) // round 190jd: Live 12.4's MPE tab gestures
    {
        hint.text = drawmode::isOn() ? tr ("MPE curve of the note, Draw Mode: [LMB] drag draws  [B] Draw Mode off  [RMB] drag erases  [Alt][LMB] clear")
                                     : tr ("MPE curve of the note: click the line: add a point  drag a point: move it  double-click a point: delete it  [B] Draw Mode  [RMB] drag erases");
        if (mpeGhost.x >= 0.0f)
            hint.value = mpeGhostText;
        else if (const auto note = mpeNoteAt (p.x); note >= 0)
            hint.value = noteValue (note);
        return hint;
    }
    if (velocityArea().contains (p) && mpeLaneAt (p) != 0)
    {
        hint.text = tr ("MPE curve of the note: [LMB] drag draws  drag a point: move it  double-click a point: delete it  [RMB] drag erases  [Alt][LMB] clear");
        if (const auto note = mpeNoteAt (p.x); note >= 0)
            hint.value = noteValue (note);
        return hint;
    }

    if (velocityArea().contains (p) && clipLaneIndex() >= 0) // round 192c
    {
        hint = clipLaneHint (p);
        if (hint.value.isNotEmpty())
            hint.value = at + "  " + hint.value;
        return hint;
    }

    if (velocityArea().contains (p))
    {
        hint.text = tr ("{0} lane: [LMB] drag draws  [RMB] drag draws a line  [Shift][LMB] one value  [Alt][LMB] reset  [Alt][Wheel] over a note: adjust",
                        { laneName() });
        // round 190tb (capture B1): FL's "2:01:01  Velocity - 46%", the lane's level under the mouse (not the note's)
        const auto lane = velocityArea();
        const auto level = juce::jlimit (0.0f, 1.0f, (float) (lane.getBottom() - 2 - p.y) / (float) juce::jmax (1, lane.getHeight() - 8));
        auto levelText = laneValueText (level);
        if (levelText.isEmpty()) // (as the lane's drag says it: the percent)
            levelText = juce::String (juce::roundToInt (level * 100.0f)) + "%";
        hint.value = at + "  " + laneName() + " - " + levelText;
        if (h.note >= 0)
            hint.value << "  (" << noteValue (h.note) << ")";
        return hint;
    }

    if (p.y >= rulerTop && p.y < headerHeight && p.x >= keyboardWidth)
    {
        hint.text = tr ("Ruler: [LMB] position  [Alt] no snap  [Ctrl][LMB], [RMB] or [2xLMB] drag selects the notes in a time range  [Shift][LMB] drag: move it  [Ctrl][Wheel] or a pinch: zoom  [Shift][Wheel] scroll");
        // round 190tb (capture B1): "2:10:19  0'03''" (the time from the pattern's start at the song's tempo)
        hint.value = at + "  " + juce::String (readout::clock (juce::jmax (0.0, xToTick (p.x)) * 60.0 / (juce::jmax (1.0, song.bpm) * ppq)));
        return hint;
    }

    if (! gridArea().contains (p))
        return hint;

    if (h.stretch)
    {
        hint.text = tr ("Stretch handle: [LMB] drag stretches or squeezes the selected notes in time (from the selection's start)  [Alt] no snap");
        hint.value = tr ("{0} selected", { juce::String ((int) selection.size()) });
        return hint;
    }

    if (h.note < 0 && h.ghost >= 0)
    {
        const auto ghostChannel = notes[(std::size_t) h.ghost].channel;
        const auto name = ghostChannel >= 0 && ghostChannel < (int) song.channels.size()
                              ? lynx::utf8text::toJuce (song.channels[(std::size_t) ghostChannel].name)
                              : juce::String();
        hint.text = editGhosts ? tr ("Ghost note of {0} (editable): [LMB] edit it (switches to {0})  [RMB] deletes it  [Ctrl][Alt][V] read-only ghosts",
                                     { name })
                               : tr ("Ghost note of {0}: double [RMB] edits that channel  [Alt][V] hides ghost notes  [Ctrl][Alt][V] makes them editable",
                                     { name });
        hint.value = keyName (notes[(std::size_t) h.ghost].key);
        return hint;
    }

    if (mpeStacked && (mpePitchPointAt (p).first >= 0 || (h.note >= 0 && isSelected (h.note)))) // round 190jd: Live's pitch on the notes
    {
        hint.text = tr ("Pitch on the note: [LMB] click adds a pitch point  drag a point: bend in semitones  [Shift] fine  double-click a point: delete it");
        hint.value = h.note >= 0 ? noteValue (h.note) : keyName (h.key);
        return hint;
    }

    const auto action = leftActionFor (h, mods);
    // round 190up: FL's Shift toggles (the shared hint says "[Shift] adds", which the LYNX extra shiftSelectsInDraw does)
    hint.text = action == gesture::Action::boxSelect && ! shiftSelectsInDraw ? tr ("[LMB] drag draws a selection box  [Shift] adds or takes out")
                                                                              : actionHint (action, false);
    hint.value = h.note >= 0 ? noteReadout (h.note) : at + "  " + juce::String (readout::key (keyName (h.key).toStdString(), h.key));
    return hint;
}

void PianoRollComponent::mouseDoubleClick (const juce::MouseEvent& e)
{
    const LaneScope laneScope (*this, stackedLaneAt (e.getPosition())); // (round 190on)
    if (velocityArea().contains (e.getPosition()) && mpeDoubleClick (e))
        return;
    if (mpeStacked && gridArea().contains (e.getPosition()) && mpePitchDoubleClick (e)) // round 190jd
        return;
    if (! gridArea().contains (e.getPosition()) || e.mods.isRightButtonDown() || flmods::ctrl (e.mods))
        return;

    // the first click of this double click created the note: that was drawing, not opening it
    if (juce::Time::getMillisecondCounter() - createdAt < 800)
        return;

    bool edge = false;
    const auto hit = noteAt (e.x, e.y, edge);

    if (hit < 0)
        return;

    const auto indices = isSelected (hit) ? selection : std::vector<int> { hit };
    const auto& n = currentPattern (engine.getSong()).notes[(std::size_t) hit];
    const auto area = juce::Rectangle<int> ((int) tickToX ((double) n.start), keyToY (n.key), juce::jmax (8, (int) (n.length * pixelsPerTick)), rowHeight);
    showNoteInspector (engine, indices, hit, localAreaToGlobal (area));
}

std::unique_ptr<juce::Component> PianoRollComponent::makeNoteInspectorForSnapshot (bool singleNote)
{
    if (selection.empty())
        selectAll();

    if (selection.empty())
        return nullptr;

    return makeNoteInspector (engine, singleNote ? std::vector<int> { selection.front() } : selection, selection.front());
}

int PianoRollComponent::liveVelocityHoverForSnapshot (bool dragging)
{
    setDocked (true);
    velocityHeight = defaultVelocityHeight; // (the lane enlarged by its divider, as in capture 190mf B2)
    liveNoteColour = juce::Colour (0xff3fb7c9);
    rowHeight = 18;
    pixelsPerTick = 64.0 / ticksPerStep;
    resized();
    scrollToNotes (false);
    const auto notes = channelNotes();
    if (notes.empty())
        return -1;
    const auto pick = notes[juce::jmin ((std::size_t) 1, notes.size() - 1)]; // (the second note: clear of the lane's left edge)
    const auto& n = currentPattern (engine.getSong()).notes[(std::size_t) pick];
    const auto lane = velocityArea();
    const auto at = juce::Point<int> ((int) tickToX ((double) n.start), lane.getBottom() - 2 - juce::roundToInt ((float) (lane.getHeight() - 8) * n.velocity));
    lastMouse = at;
    updateHover (at, {});
    if (dragging)
    {
        selection = { pick };
        drag = Drag::velocity;
    }
    repaint();
    return juce::roundToInt (n.velocity * 127.0f);
}

ui::Hint PianoRollComponent::hoverForSnapshot()
{
    rowHeight = 18;
    pixelsPerTick = 64.0 / ticksPerStep;
    scrollToNotes (false);
    const auto notes = channelNotes();

    if (notes.empty())
        return {};

    const auto& n = currentPattern (engine.getSong()).notes[(std::size_t) notes.front()];
    const auto at = juce::Point<int> ((int) tickToX ((double) (n.start + n.length)) - 2, keyToY (n.key) + rowHeight / 2);
    updateHover (at, {});
    return hintAt (at);
}

// --- tools ---------------------------------------------------------------------------

void PianoRollComponent::cutWithKnife (juce::Point<int> from, juce::Point<int> to, bool snapOn)
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<std::pair<int, std::int64_t>> cuts;

    if (from.getDistanceFrom (to) < 3)
    {
        // a click: cuts the note under the cursor
        bool edge = false;
        if (const auto hit = noteAt (from.x, from.y, edge); hit >= 0)
            cuts.push_back ({ hit, snap (halfOn (xToTick (from.x), snapOn), snapOn) });
    }
    else
    {
        // a line: every note row it crosses is cut where the line passes
        const auto top = juce::jmin (from.y, to.y), bottom = juce::jmax (from.y, to.y);

        for (int i = 0; i < (int) notes.size(); ++i)
        {
            const auto& n = notes[(std::size_t) i];

            if (! edits (n))
                continue;

            const auto rowY = keyToY (n.key) + rowHeight / 2;

            if (rowY < top - rowHeight / 2 || rowY > bottom + rowHeight / 2)
                continue;

            const auto y = juce::jlimit (top, bottom, rowY);
            const auto x = from.y == to.y ? (double) from.x : from.x + (double) (y - from.y) * (to.x - from.x) / (double) (to.y - from.y);
            const auto tick = snap (halfOn (xToTick ((int) std::round (x)), snapOn), snapOn);

            if (tick > n.start && tick < n.start + n.length)
                cuts.push_back ({ i, tick });
        }
    }

    if (cuts.empty())
        return;

    setSelection ({});
    editNotes ([&cuts] (Pattern& p) {
        for (auto [index, tick] : cuts)
            noteedit::split (p, index, tick);
    });
    sortNotes();
}

void PianoRollComponent::zoomToTicks (double from, double to)
{
    if (to - from < 1.0)
        return;

    // (round 190qe, UX-A3: glides with Animations on)
    settleViewGlide();
    auto target = currentView();
    target.pixelsPerUnit = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, gridArea().getWidth() / (to - from));
    target.scroll = juce::jmax (0.0, from);
    showView (clampedView (target));
}

void PianoRollComponent::zoomIn (int anchorX)
{
    const auto anchor = xToTick (anchorX);
    pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, pixelsPerTick * 2.0);
    scrollTicks = juce::jmax (0.0, anchor - (anchorX - keyboardWidth) / pixelsPerTick);
    updateScrollBars();
    repaint();
}

void PianoRollComponent::zoomOut (int anchorX)
{
    const auto anchor = xToTick (anchorX);
    pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, pixelsPerTick / 2.0);
    scrollTicks = juce::jmax (0.0, anchor - (anchorX - keyboardWidth) / pixelsPerTick);
    updateScrollBars();
    repaint();
}

void PianoRollComponent::seekAt (int x, bool snapOn)
{
    const auto& song = engine.getSong();
    const auto tick = (double) rulerTick (xToTick (x), snapOn); // (the nearest line, as in the Playlist: FL has one rule for both)
    const auto target = transportedit::patternSeekTarget (song, song.currentPattern, tick, engine.getTransport().positionTicks.load());
    if (target < 0.0)
    {
        // Song mode and no clip of this pattern: play the pattern on its own from there
        engine.editSong ([] (Song& s) { s.mode = PlayMode::pattern; }, false);
        knownMode = (int) PlayMode::pattern; // (a time selection does not take this position to its start)
        engine.seek (juce::jmax (0.0, tick));
        EditorGlobals::get().markSeek ((std::int64_t) juce::jmax (0.0, tick), false); // FL: Stop goes back here (issue #169)
        return;
    }
    engine.seek (target);
    EditorGlobals::get().markSeek ((std::int64_t) target, song.mode == PlayMode::song);
}

void PianoRollComponent::listenAt (int x)
{
    // plays the channel's notes that sound at the tick under the mouse
    const auto tick = (std::int64_t) xToTick (x);
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto channel = engine.getSelectedChannel();
    std::vector<int> keys;
    std::vector<float> velocities;

    for (const auto& n : notes)
        if (n.channel == channel && ! n.muted && n.start <= tick && n.start + n.length > tick
            && std::find (keys.begin(), keys.end(), n.key) == keys.end())
        {
            keys.push_back (n.key);
            velocities.push_back (n.velocity);
        }

    for (auto k : listenKeys)
        if (std::find (keys.begin(), keys.end(), k) == keys.end())
            listenNotes.release (listenChannel, k);

    if (channel != listenChannel)
        listenNotes.releaseAll();

    for (std::size_t i = 0; i < keys.size(); ++i)
        if (! listenNotes.isHeld (channel, keys[i]))
            listenNotes.press (channel, keys[i], velocities[i]);

    listenKeys = keys;
    listenChannel = channel;
}

void PianoRollComponent::stopListening()
{
    listenNotes.releaseAll();
    listenKeys.clear();
}

void PianoRollComponent::refreshChannelBox()
{
    const auto& song = engine.getSong();
    std::vector<bool> hasNotes (song.channels.size(), false);

    for (const auto& n : currentPattern (song).notes)
        if (n.channel >= 0 && n.channel < (int) hasNotes.size())
            hasNotes[(std::size_t) n.channel] = true;

    juce::StringArray names;
    names.add (tr ("All")); // (issue #12: every channel's notes; drawn bold)
    for (std::size_t c = 0; c < song.channels.size(); ++c)
        names.add ((hasNotes[c] ? juce::String::fromUTF8 ("\xe2\x97\x8f ") : juce::String ("    ")) + lynx::utf8text::toJuce (song.channels[c].name));

    // only rebuilds when something changed (rebuilding closes an open menu)
    bool same = channelBox.getNumItems() == names.size();
    for (int i = 0; same && i < names.size(); ++i)
        same = channelBox.getItemText (i) == names[i];

    if (! same)
    {
        // the bold "All" at the top, as a custom item (a ComboBox item has no font of its own)
        struct BoldItem final : juce::PopupMenu::CustomComponent
        {
            explicit BoldItem (juce::String t) : text (std::move (t)) {}
            void getIdealSize (int& w, int& h) override
            {
                w = 160;
                h = 24;
            }
            void paint (juce::Graphics& g) override
            {
                if (isItemHighlighted())
                {
                    g.setColour (theme::colour::accent.withAlpha (theme::alpha::fill));
                    g.fillRect (getLocalBounds());
                }
                g.setColour (theme::colour::textPrimary);
                g.setFont (theme::font (theme::type::body, true));
                g.drawText (text, getLocalBounds().withTrimmedLeft (12), juce::Justification::centredLeft, true);
            }
            juce::String text;
        };
        channelBox.clear (juce::dontSendNotification);
        juce::PopupMenu::Item all (names[0]);
        all.itemID = allChannelsId;
        all.customComponent = new BoldItem (names[0]);
        channelBox.getRootMenu()->addItem (std::move (all));
        channelBox.getRootMenu()->addSeparator();
        for (int i = 1; i < names.size(); ++i)
            channelBox.addItem (names[i], i);
    }

    channelBox.setSelectedId (allChannels ? allChannelsId : engine.getSelectedChannel() + 1, juce::dontSendNotification);
}

void PianoRollComponent::setAllChannels (bool on)
{
    if (allChannels == on)
        return;
    allChannels = on;
    selection.clear();
    stopListening();
    refreshChannelBox();
    repaint();
}

void PianoRollComponent::stepChannel (int direction, bool withNotesOnly)
{
    const auto& song = engine.getSong();
    const auto count = (int) song.channels.size();

    if (count == 0)
        return;

    std::vector<bool> hasNotes ((std::size_t) count, false);
    for (const auto& n : currentPattern (song).notes)
        if (n.channel >= 0 && n.channel < count)
            hasNotes[(std::size_t) n.channel] = true;

    auto channel = engine.getSelectedChannel();

    for (int step = 0; step < count; ++step)
    {
        channel += direction;

        if (channel < 0 || channel >= count)
            return; // stops at the ends

        if (! withNotesOnly || hasNotes[(std::size_t) channel])
        {
            engine.setSelectedChannel (channel);
            return;
        }
    }
}

void PianoRollComponent::runNamedOperation (undonames::Action action, const std::function<std::vector<int> (Pattern&, const std::vector<int>&)>& op)
{
    const AudioEngine::NamedEdit named (engine, action); // (round 190td: FL's tool names, capture F5)
    runOperation (op);
}

void PianoRollComponent::runOperation (const std::function<std::vector<int> (Pattern&, const std::vector<int>&)>& op)
{
    const auto target = selectionOrAll();

    if (target.empty())
        return;

    const auto hadSelection = ! selection.empty();
    std::vector<int> result;
    editNotes ([&] (Pattern& p) { result = op (p, target); });
    setSelection (hadSelection ? result : std::vector<int> {});
    sortNotes();
}

// FL's "Discard lengths" (Shift+D, round 190tc, live check raw/d1 / d5; issue #551): the selected notes — every note of the
// channel when none is selected — get the snap's length, or none (FL's pills, core/NoLength.h) with the snap off; one undo
// step, the selection kept
void PianoRollComponent::discardLengths()
{
    runOperation ([snap = gridTicks()] (Pattern& p, const std::vector<int>& t) {
        for (const auto i : t)
            if (i >= 0 && i < (int) p.notes.size())
                nolength::discard (p.notes[(std::size_t) i], snap);
        return t;
    });
}

// Round 190pm (research190oe P19): ratchets and Conditions for the selected notes (all when none is selected), the Fill
// switch and the lanes; LYNX additions next to Chance
juce::PopupMenu PianoRollComponent::repeatsMenu()
{
    juce::PopupMenu menu;
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto target = selectionOrAll();
    const auto all = [&] (const std::function<bool (const Note&)>& test) {
        return ! target.empty() && std::all_of (target.begin(), target.end(), [&] (int i) { return i >= 0 && i < (int) notes.size() && test (notes[(std::size_t) i]); });
    };
    const auto setAll = [this] (std::function<void (Note&)> change) {
        runOperation ([change] (Pattern& p, const std::vector<int>& t) {
            for (auto i : t)
                if (i >= 0 && i < (int) p.notes.size())
                    change (p.notes[(std::size_t) i]);
            return t;
        });
    };

    juce::PopupMenu ratchets;
    ratchets.addItem (tr ("No ratchets"), true, all ([] (const Note& n) { return ! n.hasRatchets(); }), [setAll] { setAll ([] (Note& n) { n.ratchets = 0; }); });
    for (int count = 2; count <= noterepeat::maxRatchets; ++count)
        ratchets.addItem (tr ("{0} strikes", { juce::String (count) }), true, all ([count] (const Note& n) { return n.ratchets == count; }),
                          [setAll, count] { setAll ([count] (Note& n) { n.ratchets = count; }); });
    ratchets.addSeparator();
    for (const auto& [name, bend] : { std::pair { TR_NOOP ("Even velocity"), 0.0f }, { TR_NOOP ("Fade out (to 30%)"), -0.7f },
                                      { TR_NOOP ("Fade in (from 50%)"), 1.0f } })
    {
        const auto b = bend;
        ratchets.addItem (tr (name), true, all ([b] (const Note& n) { return n.ratchetVelocity == b; }), [setAll, b] { setAll ([b] (Note& n) { n.ratchetVelocity = b; }); });
    }
    menu.addSubMenu (tr ("Ratchets"), ratchets);

    juce::PopupMenu condition;
    for (int c = notecondition::always; c < notecondition::count; ++c)
        condition.addItem (tr (noteconditions::occurrenceName (c)), true,
                           all ([c] (const Note& n) { return n.condition == c && n.cycle <= 1; }),
                           [setAll, c] { setAll ([c] (Note& n) { n.condition = (std::uint8_t) c; n.cycle = 0; n.cycleMask = 0; }); });
    condition.addSeparator();
    for (int length = 2; length <= noteconditions::maxPresetCycle; ++length)
    {
        juce::PopupMenu cycle;
        for (int pass = 1; pass <= length; ++pass)
        {
            const auto mask = (std::uint16_t) (1u << (pass - 1));
            cycle.addItem (juce::String (noteconditions::cycleText (length, mask)), true,
                           all ([length, mask] (const Note& n) { return n.cycle == length && n.cycleMask == mask; }),
                           [setAll, length, mask] { setAll ([length, mask] (Note& n) { n.cycle = (std::uint8_t) length; n.cycleMask = mask; }); });
        }
        if (length == 4) // (two of four: Bitwig's Recurrence with two passes lit)
        {
            cycle.addSeparator();
            for (const std::uint16_t mask : { (std::uint16_t) 0b0101, (std::uint16_t) 0b1010 })
                cycle.addItem (juce::String (noteconditions::cycleText (4, mask)), true,
                               all ([mask] (const Note& n) { return n.cycle == 4 && n.cycleMask == mask; }),
                               [setAll, mask] { setAll ([mask] (Note& n) { n.cycle = 4; n.cycleMask = mask; }); });
        }
        condition.addSubMenu (tr ("Cycle of {0} passes", { juce::String (length) }), cycle);
    }
    condition.addItem (tr ("No cycle"), true, all ([] (const Note& n) { return n.cycle <= 1; }), [setAll] { setAll ([] (Note& n) { n.cycle = 0; n.cycleMask = 0; }); });
    menu.addSubMenu (tr ("Condition"), condition);

    menu.addSeparator();
    menu.addItem (tr ("Fill (the notes with a Fill condition play)"), true, chance::fillSwitch().load(), [this] {
        chance::fillSwitch().store (! chance::fillSwitch().load());
        repaint();
    });
    menu.addItem (tr ("Reset ratchets and conditions"), [setAll] {
        setAll ([] (Note& n) {
            n.ratchets = 0;
            n.ratchetVelocity = 0.0f;
            n.condition = notecondition::always;
            n.cycle = 0;
            n.cycleMask = 0;
        });
    });
    menu.addSeparator();
    menu.addItem (tr ("Show the ratchets lane"), true, laneId() == laneRatchets, [this] { laneBox.setSelectedId (laneRatchets); });
    menu.addItem (tr ("Show the condition lane"), true, laneId() == laneCondition, [this] { laneBox.setSelectedId (laneCondition); });
    return menu;
}

juce::PopupMenu PianoRollComponent::customisedMoreMenu()
{
    auto menu = moreMenu();
    menuui::apply (menu, "Piano Roll"); // round 190tr (#300): the user's menu (Customize › Menus)
    return menu;
}

void PianoRollComponent::showMoreMenu()
{
    // (round 190yv, a11yKeyboard 4d044a: from the keyboard at the selection, menukey::place)
    customisedMoreMenu().showMenuAsync (ui::menukey::place (juce::PopupMenu::Options().withTargetComponent (&moreButton)));
}

bool PianoRollComponent::openContextMenuFromKeyboard()
{
    // round 190yv (a11yKeyboard 4d044a): the More menu at the selected notes (their bounds in view), else the grid's middle
    if (! isShowing())
        return false;
    const auto& notes = currentPattern (engine.getSong()).notes;
    juce::Rectangle<float> area;
    for (auto i : selection)
        if (i >= 0 && i < (int) notes.size())
            area = area.isEmpty() ? noteRect (notes[(std::size_t) i]) : area.getUnion (noteRect (notes[(std::size_t) i]));
    const auto grid = gridArea();
    auto at = area.toNearestInt().getIntersection (grid);
    if (at.isEmpty())
        at = grid.withSizeKeepingCentre (1, 1);
    const ui::menukey::ScopedAnchor anchor (ui::menukey::anchorFor (*this, at));
    showMoreMenu();
    return true;
}

juce::PopupMenu PianoRollComponent::moreMenu()
{
    const auto grid = gridTicks();
    const auto bar = engine.getSong().barTicks();
    juce::PopupMenu menu;
    menu.addSubMenu (theme::mnemonic (tr ("File"), 'F'), fileMenu());
    menu.addSubMenu (theme::mnemonic (tr ("Edit"), 'E'), editMenu());
    menu.addSubMenu (theme::mnemonic (tr ("View"), 'V'), viewMenu());
    menu.addSubMenu (tr ("Time markers"), markersMenu());
    menu.addSeparator();
    menu.addSectionHeader (tr ("Note operations (selection, or all notes)"));
    menu.addItem (tr ("Chop to grid") + "\tCtrl+U", [this, grid] { runNamedOperation (undonames::Action::noteChop, [grid] (Pattern& p, const std::vector<int>& t) { return noteedit::chop (p, t, grid); }); });
    menu.addItem (tr ("Join touching notes") + keyText ("pianoRoll.glue"), [this] { runNamedOperation (undonames::Action::noteGlue, [] (Pattern& p, const std::vector<int>& t) { noteedit::join (p, t); return std::vector<int> {}; }); });
    menu.addItem (tr ("Make legato") + keyText ("pianoRoll.legato"), [this] { runNamedOperation (undonames::Action::noteLegato, [] (Pattern& p, const std::vector<int>& t) { noteedit::legato (p, t); return t; }); });
    menu.addItem (tr ("Shrink to grid") + keyText ("pianoRoll.shrinkToGrid"), [this, grid] { runOperation ([grid] (Pattern& p, const std::vector<int>& t) { noteedit::shrinkToGrid (p, t, grid); return t; }); });
    menu.addItem (tr ("Discard lengths") + keyText ("pianoRoll.discardLengths"), [this] { discardLengths(); }); // (FL's, round 190tc)
    menu.addItem (tr ("Quantize starts") + keyText ("pianoRoll.quantizeStarts"), [this] { quantizeOperation (0); });
    menu.addItem (tr ("Quantize starts 50% (halfway to the grid)") + keyText ("pianoRoll.quantizeHalf"), [this] { quantizeOperation (2); });
    menu.addItem (tr ("Quantize starts and lengths") + keyText ("pianoRoll.quickQuantize"), [this] { quantizeOperation (1); });
    menu.addItem (tr ("Rotate left within the bar") + keyText ("pianoRoll.rotateLeft"), [this, grid, bar] { runNamedOperation (undonames::Action::noteRotate, [grid, bar] (Pattern& p, const std::vector<int>& t) { noteedit::rotate (p, t, grid, bar, -1); return t; }); });
    menu.addItem (tr ("Rotate right within the bar") + keyText ("pianoRoll.rotateRight"), [this, grid, bar] { runNamedOperation (undonames::Action::noteRotate, [grid, bar] (Pattern& p, const std::vector<int>& t) { noteedit::rotate (p, t, grid, bar, 1); return t; }); });
    menu.addSeparator();
    menu.addSubMenu (theme::mnemonic (tr ("Tools"), 'T'), toolsMenu());
    menu.addSubMenu (theme::mnemonic (tr ("Select"), 'S'), selectMenu());
    {
        juce::PopupMenu zoom;
        zoom.addItem (tr ("Zoom in") + keyText ("pianoRoll.zoomIn"), [this] { runAction ("pianoRoll.zoomIn"); });
        zoom.addItem (tr ("Zoom out") + keyText ("pianoRoll.zoomOut"), [this] { runAction ("pianoRoll.zoomOut"); });
        zoom.addItem (tr ("Zoom: one bar") + keyText ("pianoRoll.zoom1"), [this] { runAction ("pianoRoll.zoom1"); });
        zoom.addItem (tr ("Zoom: four bars") + keyText ("pianoRoll.zoom2"), [this] { runAction ("pianoRoll.zoom2"); });
        zoom.addItem (tr ("Zoom: sixteen bars") + keyText ("pianoRoll.zoom3"), [this] { runAction ("pianoRoll.zoom3"); });
        zoom.addItem (tr ("Zoom to show everything") + keyText ("pianoRoll.zoomAll"), [this] { runAction ("pianoRoll.zoomAll"); });
        zoom.addItem (tr ("Zoom to the selection") + keyText ("pianoRoll.zoomSelection"), [this] { runAction ("pianoRoll.zoomSelection"); });
        zoom.addItem (tr ("Previous view"), viewStack.depth() > 0, false, [this] { runAction ("pianoRoll.previousView"); }); // round 190qe
        zoom.addItem (tr ("Center the view on the playhead") + keyText ("pianoRoll.centrePlayhead"), [this] { runAction ("pianoRoll.centrePlayhead"); });
        zoom.addSeparator();
        zoom.addItem (tr ("Taller keys") + "\tCtrl+Alt+Wheel", [this] { rowHeight = juce::jmin (gesture::maxKeyHeight, rowHeight + 2); updateScrollBars(); repaint(); });
        zoom.addItem (tr ("Shorter keys"), [this] { rowHeight = juce::jmax (gesture::minKeyHeight, rowHeight - 2); updateScrollBars(); repaint(); });
        menu.addSubMenu (tr ("Zoom"), zoom);
    }
    menu.addSeparator();
    menu.addItem (tr ("Snap notes to the scale") + keyText ("pianoRoll.scaleSnap"), scaleIndex() > 0, scaleSnap, [this] { setScaleSnap (! scaleSnap); });
    menu.addItem (tr ("Fold to the scale (hide the other keys and their notes)"), scaleIndex() > 0, foldToScale,
                  [this] { setFoldToScale (! foldToScale); });
    menu.addItem (tr ("Chord stamp: the clicked key is the top note"), true, chordTopDown, [this] { chordTopDown = ! chordTopDown; });
    // the chord stamp's list (round 190j, discussion #10): the toolbar's chord box is hidden in a narrow window, so
    // the stamp is always in this menu too
    menu.addSubMenu (tr ("Chord stamp"), stampMenu(), true, juce::Image(), chordBox.getSelectedId() > 1);
    menu.addItem (tr ("Stamp: none (single notes)") + keyText ("pianoRoll.stampNone"), chordBox.getSelectedId() != 1, false,
                  [this] { runAction ("pianoRoll.stampNone"); });
    menu.addItem (tr ("Move the notes onto the scale"), scaleIndex() > 0, false, [this] {
        const auto root = scaleRoot(), scale = scaleIndex();
        runOperation ([root, scale] (Pattern& p, const std::vector<int>& t) { notetools::snapNotesToScale (p, t, root, scale); return t; });
    });
    menu.addSeparator();
    menu.addItem (tr ("Note names on every key"), true, notenames::everyKeyNamed(), [this] {
        notenames::setEveryKeyNamed (! notenames::everyKeyNamed()); // (round 190vt: All notes on every key, or FL's Root notes)
        if (onNoteNamesChanged != nullptr)
            onNoteNamesChanged(); // (saved with the settings)
        repaint();
    });
    // (round 190td: FL's name for it in the Pattern layout, its Edit menu's "Allow resizing from left")
    menu.addItem ((layoutstyle::current() == layoutstyle::Style::pattern ? tr ("Allow resizing from left") : tr ("Resize notes from the left edge too"))
                      + keyText ("pianoRoll.resizeFromLeft"),
                  true, resizeFromLeft(), [this] { toggleResizeFromLeft(); });
    // issue #183: FL keeps placed and dragged notes silent while the song / pattern plays; this hears them anyway
    menu.addItem (tr ("Preview notes while playing"), true, previewWhilePlaying, [] {
        previewWhilePlaying = ! previewWhilePlaying;
        if (EditorGlobals::get().onOptionsChanged)
            EditorGlobals::get().onOptionsChanged(); // (saved with the UI settings)
    });
    menu.addItem (tr ("Show ghost notes") + keyText ("pianoRoll.ghostNotes"), true, showGhosts,
                  [this] { ghostButton.setToggleState (! ghostButton.getToggleState(), juce::sendNotificationSync); });
    menu.addItem (tr ("Ghost notes are editable") + keyText ("pianoRoll.ghostEditable"), true, editGhosts, [this] {
        editGhosts = ! editGhosts;
        if (editGhosts && ! showGhosts)
            ghostButton.setToggleState (true, juce::sendNotificationSync);
        repaint();
    });
    menu.addSubMenu (tr ("Ghost channels"), ghostChannelsMenu());
    menu.addSeparator();
    menu.addSubMenu ("MIDI", midiMenu());
    return menu;
}

bool PianoRollComponent::ghostShown (int channel) const noexcept
{
    const auto& channels = engine.getSong().channels;
    return channel < 0 || channel >= (int) channels.size() || ! channels[(std::size_t) channel].ghostHidden;
}

void PianoRollComponent::setGhostChannels (const std::function<bool (int channel, bool shown)>& show)
{
    engine.editSong ([&show] (Song& s) {
        for (int c = 0; c < (int) s.channels.size(); ++c)
            s.channels[(std::size_t) c].ghostHidden = ! show (c, ! s.channels[(std::size_t) c].ghostHidden);
    }, false);
    engine.markModified();
    if (! showGhosts) // choosing what to ghost shows the ghosts
        ghostButton.setToggleState (true, juce::sendNotificationSync);
    repaint();
}

juce::PopupMenu PianoRollComponent::ghostChannelsMenu()
{
    // FL 2026's ghost notes button menu (round 166d [SHOT], right-click on it): "Ghost channels", All, None, then every
    // channel with a check mark (the edited one in bold); a click toggles that channel's ghost notes
    struct ChannelItem final : juce::PopupMenu::CustomComponent
    {
        ChannelItem (juce::String t, bool tick, bool bold) : text (std::move (t)), ticked (tick), strong (bold) {}
        void getIdealSize (int& w, int& h) override
        {
            w = juce::jlimit (140, 420, 40 + juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::body, true), text));
            h = 22;
        }
        void paint (juce::Graphics& g) override
        {
            if (isItemHighlighted())
            {
                g.setColour (theme::colour::accent.withAlpha (theme::alpha::fill));
                g.fillRect (getLocalBounds());
            }
            auto area = getLocalBounds();
            const auto tickArea = area.removeFromLeft (24).toFloat();
            if (ticked)
                icons::draw (g, Icon::check, tickArea.withSizeKeepingCentre (12.0f, 12.0f), theme::colour::textPrimary);
            g.setColour (ticked ? theme::colour::textPrimary : theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::body, strong));
            g.drawText (text, area.withTrimmedRight (8), juce::Justification::centredLeft, true);
        }
        juce::String text;
        bool ticked, strong;
    };

    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Ghost channels"));
    menu.addItem (tr ("All"), [this] { setGhostChannels ([] (int, bool) { return true; }); });
    menu.addItem (tr ("None"), [this] { setGhostChannels ([] (int, bool) { return false; }); });
    menu.addSeparator();
    const auto& song = engine.getSong();
    const auto current = engine.getSelectedChannel();
    for (int c = 0; c < (int) song.channels.size(); ++c)
    {
        const auto name = lynx::utf8text::toJuce (song.channels[(std::size_t) c].name);
        juce::PopupMenu::Item item (name);
        item.customComponent = new ChannelItem (name, ghostShown (c), c == current);
        item.action = [this, c] { setGhostChannels ([c] (int k, bool shown) { return k == c ? ! shown : shown; }); };
        menu.addItem (std::move (item));
    }
    return menu;
}

void PianoRollComponent::openMidiTools()
{
    const juce::Component::SafePointer<PianoRollComponent> safe (this);
    auto panel = std::make_unique<MidiToolsPanel> (
        engine,
        [safe] {
            MidiToolsPanel::Target t;
            if (safe != nullptr)
            {
                t.pattern = safe->engine.getSong().currentPattern;
                t.indices = safe->midiToolNotes (t.selected);
                t.grid = safe->midiToolGrid();
                std::tie (t.from, t.to) = safe->drawnTimeSelection(); // round 190fm: Generate writes into the time selection
                t.channel = safe->engine.getSelectedChannel();
            }
            return t;
        },
        [safe] (const std::vector<int>& indices) {
            if (safe != nullptr)
                safe->selectMidiToolResult (indices);
        });
    struct Padded final : juce::Component // (the panel with a margin, on the window's background)
    {
        explicit Padded (std::unique_ptr<MidiToolsPanel> p) : panel (std::move (p))
        {
            addAndMakeVisible (*panel);
            setSize (MidiToolsPanel::panelWidth + 16, MidiToolsPanel::panelHeight + 12);
        }
        void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }
        void resized() override { panel->setBounds (getLocalBounds().reduced (8, 6)); }
        std::unique_ptr<MidiToolsPanel> panel;
    };
    openToolWindow (std::make_unique<Padded> (std::move (panel)), tr ("MIDI Tools"), "midiTools");
}

// round 190ty (issue #369): the toolbar's scale as the Chord helper's key hint (its root and degrees; no degrees without
// a scale, or with Automatic: a guess from the notes, not the user's choice)
std::pair<int, std::vector<int>> PianoRollComponent::chordHelperScale() const
{
    if (isAutoScale() || scaleIndex() <= 0 || scaleIndex() >= (int) notetools::scales().size())
        return {};
    return { scaleRoot(), notetools::scales()[(std::size_t) scaleIndex()].intervals };
}

void PianoRollComponent::openChordHelper()
{
    const juce::Component::SafePointer<PianoRollComponent> safe (this);
    const auto look = ChordHelperPanel::lookNow();
    auto panel = std::make_unique<ChordHelperPanel> (
        engine,
        [safe] {
            ChordHelperPanel::Target t;
            if (safe != nullptr)
            {
                t.pattern = safe->engine.getSong().currentPattern;
                t.channel = safe->engine.getSelectedChannel();
                t.selected = safe->selection;
                if (const auto [root, steps] = safe->chordHelperScale(); ! steps.empty())
                    t.editorScale = modalhelp::KeyHint (root, steps);
            }
            return t;
        },
        [safe] (const std::vector<int>& indices) {
            if (safe != nullptr)
                safe->selectOwnNewNotes (indices);
        },
        look);
    auto* raw = panel.get();
    openToolWindow (std::move (panel), tr ("Chord helper"), "chordHelper");
    chordHelper = raw;
}

void PianoRollComponent::selectOwnNewNotes (std::vector<int> indices)
{
    const auto& song = engine.getSong();
    if (song.currentPattern == knownPattern && engine.getSelectedChannel() == knownChannel)
        knownNoteCount = currentPattern (song).notes.size();
    setSelection (std::move (indices));
    chordPanelSelection = selection; // (the helper already read it)
}

ChordHelperPanel* PianoRollComponent::chordHelperForTests() const noexcept { return dynamic_cast<ChordHelperPanel*> (chordHelper.getComponent()); }

juce::PopupMenu PianoRollComponent::toolsMenu()
{
    // FL's piano roll Tools menu (REA round 143, EXEC capture): its groups and keys, in its order
    juce::PopupMenu menu;
    const auto grid = gridTicks();
    // round 190vt (QW-F13): FL 2026's own labels in the Pattern layout (live190cq curves190bw-03): "Randomize...", "Glue"
    const auto flLabels = layoutstyle::current() == layoutstyle::Style::pattern;
    auto tool = [this, &menu, flLabels] (NoteTool t, const char* key) { // key: the tool's key map action id
        const auto label = flLabels && t == NoteTool::randomise ? tr ("Randomize...") : tr (noteToolTitle (t)) + "...";
        menu.addItem (label + (key != nullptr ? keyText (key) : juce::String()), [this, t] { openNoteTool (t); }); // (round 190yl: the key map's key)
    };
    menu.addSectionHeader (tr ("Built-in"));
    tool (NoteTool::riffMachine, "pianoRoll.riffMachine");
    menu.addItem (tr ("Generate chord progression...") + keyText ("pianoRoll.chordProgression"), [this] { openNoteTool (NoteTool::chordProgression); });
    menu.addSeparator();
    menu.addItem (tr ("Quick legato") + keyText ("pianoRoll.legato"), [this] { runNamedOperation (undonames::Action::noteLegato, [] (Pattern& p, const std::vector<int>& t) { noteedit::legato (p, t); return t; }); });
    tool (NoteTool::articulate, "pianoRoll.articulate");
    menu.addSeparator();
    menu.addItem (tr ("Quick quantize") + keyText ("pianoRoll.quickQuantize"), [this] { quantizeOperation (1); });
    menu.addItem (tr ("Quick quantize start times") + keyText ("pianoRoll.quantizeStarts"), [this] { quantizeOperation (0); });
    menu.addItem (tr ("Quick quantize 50% (halfway to the grid)") + keyText ("pianoRoll.quantizeHalf"), [this] { quantizeOperation (2); });
    tool (NoteTool::quantize, "pianoRoll.quantize");
    menu.addSeparator();
    menu.addItem (tr ("Quick chop") + "\tCtrl+U", [this, grid] { runNamedOperation (undonames::Action::noteChop, [grid] (Pattern& p, const std::vector<int>& t) { return noteedit::chop (p, t, grid); }); });
    tool (NoteTool::chop, "pianoRoll.chop");
    menu.addSeparator();
    menu.addItem ((flLabels ? trc ("@piano roll tools: Glue") : tr ("Glue notes")) + keyText ("pianoRoll.glue"), [this] { runNamedOperation (undonames::Action::noteGlue, [] (Pattern& p, const std::vector<int>& t) { noteedit::join (p, t); return std::vector<int> {}; }); });
    menu.addSeparator();
    tool (NoteTool::arpeggiate, "pianoRoll.arpeggiate");
    tool (NoteTool::strum, "pianoRoll.strum");
    tool (NoteTool::flam, "pianoRoll.flam");
    tool (NoteTool::claw, "pianoRoll.claw");
    tool (NoteTool::limit, "pianoRoll.limit");
    tool (NoteTool::flip, "pianoRoll.flip");
    tool (NoteTool::randomise, "pianoRoll.randomise");
    menu.addSeparator();
    tool (NoteTool::scaleLevels, "pianoRoll.scaleLevels");
    tool (NoteTool::lfo, "pianoRoll.lfo");

    // FL's second column ("Scripts": Python tools shipped with FL); LYNX has its own built-in versions
    menu.addSectionHeader (tr ("More tools"));
    tool (NoteTool::euclidean, nullptr);
    tool (NoteTool::humanize, nullptr);
    tool (NoteTool::noteRepeat, nullptr);
    // Live 12's MIDI Transformations as a docked-style panel (round 190s; LYNX addition beside FL's tools above)
    menu.addItem (tr ("MIDI Tools") + "...", [this] { openMidiTools(); });
    // LYNX's Chord helper (round 190mc, discussion #105): modal interchange from the selected chord
    menu.addItem (tr ("Chord helper") + "..." + keyText ("pianoRoll.chordHelper"), [this] { openChordHelper(); });
    {
        juce::PopupMenu velocity;
        auto choose = [this] (std::function<std::vector<int> (const Pattern&, const std::vector<int>&)> pick) {
            const auto& song = engine.getSong();
            setSelection (pick (song.activePattern(), channelNotes()));
        };
        velocity.addItem (tr ("Loudest quarter"), [choose] { choose ([] (const Pattern& p, const std::vector<int>& t) { return notetools::selectLoudest (p, t, 0.25f, true); }); });
        velocity.addItem (tr ("Quietest quarter"), [choose] { choose ([] (const Pattern& p, const std::vector<int>& t) { return notetools::selectLoudest (p, t, 0.25f, false); }); });
        velocity.addSeparator();
        for (const auto& [label, lo, hi] : { std::tuple { "75-100%", 0.75f, 1.0f }, { "50-75%", 0.5f, 0.75f }, { "25-50%", 0.25f, 0.5f }, { "0-25%", 0.0f, 0.25f } })
            velocity.addItem (tr ("Velocity {0}", { juce::String (label) }), [choose, lo = lo, hi = hi] {
                choose ([lo, hi] (const Pattern& p, const std::vector<int>& t) { return notetools::selectByVelocity (p, t, lo, hi); });
            });
        if (! selection.empty())
        {
            const auto& notes = engine.getSong().activePattern().notes;
            const auto v = selection.front() < (int) notes.size() ? notes[(std::size_t) selection.front()].velocity : 0.0f;
            velocity.addSeparator();
            velocity.addItem (tr ("Same velocity as the selected note ({0}%)", { juce::String (juce::roundToInt (v * 100.0f)) }), [choose, v] {
                choose ([v] (const Pattern& p, const std::vector<int>& t) { return notetools::selectByVelocity (p, t, v - 0.005f, v + 0.005f); });
            });
        }
        menu.addSubMenu (tr ("Select by velocity"), velocity);
    }
    {
        // Live 12's note Chance (round 187c, LYNX additions): probability groups, a reset and a new draw for the project
        juce::PopupMenu chance;
        const auto several = selection.size() > 1;
        chance.addItem (tr ("Group the selected notes: play all"), several, false, [this] {
            runOperation ([] (Pattern& p, const std::vector<int>& t) { notetools::groupChance (p, t, false); return t; });
        });
        chance.addItem (tr ("Group the selected notes: play one"), several, false, [this] {
            runOperation ([] (Pattern& p, const std::vector<int>& t) { notetools::groupChance (p, t, true); return t; });
        });
        chance.addItem (tr ("Ungroup the chance of the selected notes"), [this] {
            runOperation ([] (Pattern& p, const std::vector<int>& t) { notetools::ungroupChance (p, t); return t; });
        });
        chance.addSeparator();
        chance.addItem (tr ("Reset chance and velocity range"), [this] {
            runOperation ([] (Pattern& p, const std::vector<int>& t) {
                notetools::ungroupChance (p, t);
                for (auto i : t)
                    if (i >= 0 && i < (int) p.notes.size())
                        p.notes[(std::size_t) i].chance = 1.0f, p.notes[(std::size_t) i].velocityRange = 0.0f;
                return t;
            });
        });
        chance.addItem (tr ("New chance seed (draws again for the whole project)"), [this] {
            const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt64();
            engine.editSong ([seed] (Song& s) { s.chanceSeed = seed == 0 ? 1u : seed; });
            repaint();
        });
        chance.addSeparator();
        chance.addItem (tr ("Show the chance lane"), true, laneIsChance(), [this] {
            laneBox.setSelectedId (laneChance);
        });
        menu.addSubMenu (tr ("Chance (LYNX)"), chance);
        menu.addSubMenu (tr ("Repeats and conditions (LYNX)"), repeatsMenu()); // (round 190pm)
    }
    menu.addSeparator();
    menu.addItem (tr ("Edit events..."), [this] {
        openEventEditor (engine, { AutomationTargetKind::channelVolume, engine.getSelectedChannel() });
    });

    // FL's second column: "Scripts", the Piano roll's Python scripts (round 190as)
    menu.addColumnBreak();
    menu.addSectionHeader (tr ("Scripts"));
    addScriptItems (menu);

    return menu;
}

void PianoRollComponent::openNoteTool (NoteTool tool)
{
    const auto target = selectionOrAll();

    if (target.empty() && ! noteToolGenerates (tool))
        return;

    showNoteTool (engine, tool, target, gridTicks(), [safe = juce::Component::SafePointer<PianoRollComponent> (this)] {
        if (safe != nullptr)
            safe->setSelection ({});
    });
}

void PianoRollComponent::zoomAroundCentre (double factor)
{
    // round 190qe (UX-A2): the keys zoom around the playhead while it plays on screen, else the selection's centre on
    // screen, else the view's centre (as before); the step glides with Animations on (UX-A3). Issue #276 (round 190qr,
    // the LYNX extra "Zoom around the song position"): the song position when it is in view, before all of those
    settleViewGlide();
    const auto grid = gridArea();
    const auto anchor = zoomanchor::anchorX (zoomanchor::atSongPosition() && playheadTick >= 0.0, keyZoomAnchorPx() + grid.getX(), tickToX (playheadTick),
                                             (double) grid.getX(), (double) grid.getRight())
                        - grid.getX();
    auto target = currentView();
    target.pixelsPerUnit = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, pixelsPerTick * factor);
    target.scroll = zoomanchor::scrollFor (scrollTicks, pixelsPerTick, target.pixelsPerUnit, anchor);
    showView (clampedView (target));
}

void PianoRollComponent::zoomToBars (int bars)
{
    const auto bar = metergrid::barAt (currentPattern (engine.getSong()).markers, engine.getSong().meter(), (std::int64_t) juce::jmax (0.0, scrollTicks));
    zoomToTicks ((double) bar.tick, (double) (bar.tick + bars * bar.whole));
}

void PianoRollComponent::zoomAll()
{
    const auto& song = engine.getSong();
    zoomToTicks (0.0, (double) currentPattern (song).effectiveLength (song.meter()));
}

void PianoRollComponent::zoomToSelection()
{
    const auto target = selectionOrAll();

    if (target.empty())
        return zoomAll();

    const auto& notes = currentPattern (engine.getSong()).notes;
    std::int64_t from = INT64_MAX, to = 0;
    int low = 127, high = 0;

    for (auto i : target)
    {
        const auto& n = notes[(std::size_t) i];
        from = juce::jmin (from, n.start);
        to = juce::jmax (to, n.start + n.length);
        low = juce::jmin (low, n.key);
        high = juce::jmax (high, n.key);
    }

    // round 190qe (D2-PL8): the view it leaves goes on the view stack; the same key again (the view still the one it
    // zoomed to) goes back to it
    settleViewGlide();
    const auto margin = (double) ticksPerStep;
    const auto before = currentView();
    auto view = before;
    const auto t0 = juce::jmax (0.0, (double) from - margin), t1 = (double) to + margin;
    if (t1 - t0 >= 1.0)
    {
        view.pixelsPerUnit = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, gridArea().getWidth() / (t1 - t0));
        view.scroll = t0;
    }
    view.scrollY = juce::jmax (0, rowFor ((low + high) / 2) * rowHeight - gridArea().getHeight() / 2);
    // (round 190ro, D-2: pressed again, FL's view stays; LYNX's extra goes back)
    const auto lynxKeys = zoomanchor::lynxKeysNow (layoutstyle::current() == layoutstyle::Style::pattern);
    showView (lynxKeys ? viewStack.toggle (before, clampedView (view)) : viewStack.push (before, clampedView (view)));
}

// --- round 190qe (TOP-NEXT R1): edge scroll, view stack, zoom glide, selection history ---------------------------------

// A lane stroke (velocity, Release velocity..., the event lanes): the view runs sideways only, with the lane's x range
bool PianoRollComponent::edgeOnLane() const
{
    return drag == Drag::velocity || drag == Drag::velocitySet || drag == Drag::eventDraw || drag == Drag::eventErase || drag == Drag::clipPoint;
}

// FL scrolls for notes moved and resized, the selection box, the brushes, and the lane strokes (round 190qc)
bool PianoRollComponent::edgeScrollsX() const
{
    return drag == Drag::move || drag == Drag::resize || drag == Drag::resizeLeft || drag == Drag::select || drag == Drag::paint
           || drag == Drag::drumPaint || edgeOnLane();
}

bool PianoRollComponent::edgeScrollsY() const
{
    return drag == Drag::move || drag == Drag::select || drag == Drag::paint || drag == Drag::drumPaint;
}

bool PianoRollComponent::edgeScrollFrame (double nowMs)
{
    if (! edgeDragEvent.has_value() || ! (edgeScrollsX() || edgeScrollsY()) || ! (isMouseButtonDown() || edgescroll::buttonHeldForTests))
    {
        edgeScroller.stop();
        return false;
    }
    if (juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::escapeKey))
        edgeScroller.hold();
    const auto grid = gridArea();
    const auto lane = edgeOnLane() ? velocityArea() : grid;
    const auto law = layoutstyle::current() == layoutstyle::Style::pattern ? edgescroll::Law::fl : edgescroll::Law::smooth;
    const auto quantum = (double) edgescroll::wholeQuantum (juce::Component::getApproximateScaleFactorForComponent (this));
    const auto at = edgeDragEvent->position;
    const auto step = edgeScroller.update (nowMs, at.x, at.y, grid.getX(), lane.getY(), grid.getRight(), lane.getBottom(), edgeScrollsX(),
                                           edgeScrollsY(), law, quantum);
    if (step.dx == 0.0 && step.dy == 0.0)
        return step.running;
    const auto oldTicks = scrollTicks;
    const auto oldY = scrollY;
    if (step.dx != 0.0)
        scrollTicks = juce::jmax (0.0, scrollTicks + step.dx / pixelsPerTick);
    if (step.dy != 0.0)
        scrollY = juce::jmax (0, scrollY + (int) step.dy);
    updateScrollBars();
    if (scrollTicks != oldTicks || scrollY != oldY)
    {
        // (a lane stroke goes on from where it was in the song: its last point moved with the view)
        lastVelocityX -= (int) std::lround ((scrollTicks - oldTicks) * pixelsPerTick);
        repaint();
        const auto event = *edgeDragEvent;
        mouseDrag (event);
    }
    return step.running;
}

bool PianoRollComponent::feelFrame (double nowMs)
{
    auto active = edgeScrollFrame (nowMs);
    if (viewGlide.running)
    {
        if (viewGlide.done (nowMs))
        {
            viewGlide.running = false;
            applyView (viewGlide.to);
        }
        else
            applyView (viewGlide.at (nowMs));
        active = true;
    }
    return active;
}

viewstack::View PianoRollComponent::currentView() const
{
    return { scrollTicks, pixelsPerTick, (double) scrollY };
}

void PianoRollComponent::applyView (const viewstack::View& v)
{
    pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, v.pixelsPerUnit);
    scrollTicks = juce::jmax (0.0, v.scroll);
    scrollY = juce::jmax (0, (int) std::lround (v.scrollY));
    updateScrollBars();
    repaint();
}

viewstack::View PianoRollComponent::clampedView (const viewstack::View& v)
{
    const auto saved = currentView();
    pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, v.pixelsPerUnit);
    scrollTicks = juce::jmax (0.0, v.scroll);
    scrollY = juce::jmax (0, (int) std::lround (v.scrollY));
    updateScrollBars();
    const auto clamped = currentView();
    pixelsPerTick = saved.pixelsPerUnit;
    scrollTicks = saved.scroll;
    scrollY = (int) saved.scrollY;
    updateScrollBars();
    return clamped;
}

// UX-A3: the zoom keys, fit and zoom-to-selection glide over 150 ms (ease-out) while Animations are on; off: at once
void PianoRollComponent::showView (const viewstack::View& target)
{
    if (ui::motion::enabled() && (! platform::testMode() || glide::inTests) && ui::showingOrShot (*this))
    {
        viewGlide.start (currentView(), target, juce::Time::getMillisecondCounterHiRes(), (double) gridArea().getWidth());
        if (viewGlide.running)
        {
            frames.wake();
            return;
        }
    }
    viewGlide.running = false;
    applyView (target);
}

void PianoRollComponent::settleViewGlide()
{
    if (! viewGlide.running)
        return;
    viewGlide.running = false;
    applyView (viewGlide.to);
}

// UX-A2: the zoom keys' anchor (px from the grid's left): the playhead while the pattern plays and it is on screen, else
// the centre of the selected notes when on screen, else the view's centre
double PianoRollComponent::keyZoomAnchorPx() const
{
    const auto grid = gridArea();
    // round 190ro (D-2): FL's anchor unless the LYNX extra "editing.zoomKeysLynx" is on (always outside the Pattern layout)
    if (! zoomanchor::lynxKeysNow (layoutstyle::current() == layoutstyle::Style::pattern))
    {
        const auto mouse = getMouseXYRelative();
        return zoomanchor::flKeyAnchorPx (isMouseOver (true) && grid.contains (mouse) ? std::optional<double> ((double) (mouse.x - grid.getX())) : std::nullopt,
                                          (double) grid.getWidth());
    }
    const auto& song = engine.getSong();
    const auto playing = engine.getTransport().playing.load();
    std::optional<double> playhead, selected;
    if (playing)
        if (const auto tick = transportedit::patternPlayhead (song, song.currentPattern, engine.getTransport().positionTicks.load(), -1.0, engine.patternPassTicks()); tick >= 0.0)
            playhead = tickToX (tick) - grid.getX();
    if (! selection.empty())
    {
        const auto& notes = currentPattern (song).notes;
        std::int64_t from = INT64_MAX, to = 0;
        for (auto i : selection)
            if (i >= 0 && i < (int) notes.size())
            {
                from = juce::jmin (from, notes[(std::size_t) i].start);
                to = juce::jmax (to, notes[(std::size_t) i].start + notes[(std::size_t) i].length);
            }
        if (to > from)
            selected = tickToX (0.5 * (double) (from + to)) - grid.getX();
    }
    return zoomanchor::anchorPx (zoomanchor::Source::keys, 0.0, grid.getWidth(), playing, playhead, selected);
}

std::vector<PianoRollComponent::NoteKey> PianoRollComponent::noteKeys (const std::vector<int>& indices) const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<NoteKey> keys;
    for (auto i : indices)
        if (i >= 0 && i < (int) notes.size())
        {
            const auto& n = notes[(std::size_t) i];
            keys.push_back ({ n.channel, n.key, n.start, n.length });
        }
    std::sort (keys.begin(), keys.end());
    return keys;
}

// D2-PL9: "Restore selection" — the notes a click deselected (the last 8 selections, newest first), found again by their
// channel, key, start and length
void PianoRollComponent::restoreSelection()
{
    const auto restored = selectionHistory.restore (noteKeys (selection));
    if (! restored.has_value())
    {
        ui::postHint ({ tr ("No earlier selection to restore"), {}, false, false }, 2000);
        return;
    }
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<int> indices;
    for (int i = 0; i < (int) notes.size(); ++i)
        if (const auto key = noteKeys ({ i }); ! key.empty() && std::binary_search (restored->begin(), restored->end(), key.front()))
            indices.push_back (i);
    const juce::ScopedValueSetter<bool> restoring (selectionHistory.restoring, true);
    setSelection (indices);
    repaint();
}

// D2-PL8: "Previous view" — back to the view the last "Zoom to the selection" left
void PianoRollComponent::previousView()
{
    if (const auto before = viewStack.back())
        showView (*before);
}

void PianoRollComponent::centreOnPlayhead()
{
    const auto& song = engine.getSong();
    const auto length = (double) juce::jmax<std::int64_t> (1, currentPattern (song).effectiveLength (song.meter()));
    auto tick = transportedit::patternPlayhead (song, song.currentPattern, engine.getTransport().positionTicks.load(), -1.0, engine.patternPassTicks());
    if (tick < 0.0)
        tick = std::fmod (engine.getTransport().positionTicks.load(), length);
    scrollTicks = juce::jmax (0.0, tick - gridArea().getWidth() / pixelsPerTick / 2.0);
    updateScrollBars();
    repaint();
}

void PianoRollComponent::centreOnTick (double tick, double at)
{
    scrollTicks = juce::jmax (0.0, tick - gridArea().getWidth() / pixelsPerTick * at);
    updateScrollBars();
    repaint();
}

void PianoRollComponent::ColourSwatch::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    g.setColour (theme::noteGroupColour (colourIndex, 0.85f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (over || down ? theme::colour::textPrimary : theme::colour::bg0.withAlpha (0.7f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (theme::colour::bg0.withAlpha (0.85f));
    g.setFont (theme::font (theme::type::caption, true));
    g.drawText (juce::String (colourIndex + 1), r, juce::Justification::centred, false);
}

void PianoRollComponent::colourSelection (int colour)
{
    const auto target = selection;
    if (target.empty())
        return;
    editNotes ([&] (Pattern& p) { notetools::setColour (p, target, colour); });
    repaint();
}

void PianoRollComponent::selectByColour (int colour)
{
    setSelection (notetools::selectByColour (currentPattern (engine.getSong()), channelNotes(), colour));
}

void PianoRollComponent::showColourMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Color for new notes"));
    for (int c = 0; c < noteColourCount; ++c)
        menu.addColouredItem (c + 1, tr ("Color {0}", { juce::String (c + 1) }), theme::noteGroupColour (c, 0.9f), true, c == noteColour);
    menu.addSeparator();
    menu.addItem (1000, tr ("Color the selected notes with it") + keyText ("pianoRoll.colourSelected"), ! selection.empty());
    {
        juce::PopupMenu colourAs;
        for (int c = 0; c < noteColourCount; ++c)
            colourAs.addColouredItem (2001 + c, tr ("Color {0}", { juce::String (c + 1) }), theme::noteGroupColour (c, 0.9f), true, false);
        menu.addSubMenu (tr ("Color the selected notes"), colourAs, ! selection.empty());
    }
    {
        juce::PopupMenu select;
        const auto& pattern = currentPattern (engine.getSong());
        for (int c = 0; c < noteColourCount; ++c)
            select.addColouredItem (3001 + c, tr ("Color {0}", { juce::String (c + 1) }), theme::noteGroupColour (c, 0.9f),
                                    ! notetools::selectByColour (pattern, channelNotes(), c).empty(), false);
        menu.addSubMenu (tr ("Select by color") + keyText ("pianoRoll.selectByColour"), select);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&colourButton), [safe = juce::Component::SafePointer (this)] (int id) {
        if (safe == nullptr || id <= 0)
            return;
        if (id <= noteColourCount)
        {
            safe->noteColour = id - 1;
            safe->colourButton.colourIndex = id - 1;
            safe->colourButton.repaint();
        }
        else if (id == 1000)
            safe->colourSelection (safe->noteColour);
        else if (id > 2000 && id <= 2000 + noteColourCount)
            safe->colourSelection (id - 2001);
        else if (id > 3000 && id <= 3000 + noteColourCount)
            safe->selectByColour (id - 3001);
    });
}

juce::PopupMenu PianoRollComponent::selectMenu()
{
    // FL's piano roll Select submenu (its manual): all, invert, odd, random, muted, overlapping, stacked, by colour
    juce::PopupMenu menu;
    auto choose = [this] (std::function<std::vector<int> (const Pattern&, const std::vector<int>&)> pick) {
        setSelection (pick (currentPattern (engine.getSong()), channelNotes()));
    };
    menu.addItem (theme::mnemonic (tr ("All"), 'a') + keyText ("pianoRoll.selectAll"), [this] { selectAllWithTime(); });
    menu.addItem (theme::mnemonic (tr ("Invert selection"), 'I') + keyText ("pianoRoll.invertSelection"), [this] { runAction ("pianoRoll.invertSelection"); });
    // round 190ta: FL's next three Select items (pianoroll-0227..0229), as the Playlist's
    // (FL 2026 live, raw/fl-pr-select.png: enabled with nothing selected too; then the view's span, as the Playlist's)
    menu.addItem (tr ("Select time around selection") + keyText ("pianoRoll.selectTimeAround"), [this] { runAction ("pianoRoll.selectTimeAround"); });
    const auto hasTime = timeFrom >= 0 && timeTo > timeFrom;
    menu.addItem (tr ("Select previous time") + keyText ("pianoRoll.timePrevious"), hasTime, false, [this] { runAction ("pianoRoll.timePrevious"); });
    menu.addItem (tr ("Select next time") + keyText ("pianoRoll.timeNext"), hasTime, false, [this] { runAction ("pianoRoll.timeNext"); });
    menu.addItem (theme::mnemonic (tr ("Deselect"), 'D') + "\tEsc", ! selection.empty(), false, [this] { setSelection ({}); });
    menu.addSeparator();
    // FL's Select items with their keys (round 168g): they add to the selection
    menu.addItem (theme::mnemonic (tr ("Select one at random"), 'r') + keyText ("pianoRoll.selectRandomOne"), [this] { runAction ("pianoRoll.selectRandomOne"); });
    menu.addItem (theme::mnemonic (tr ("Select more at random"), 'r') + keyText ("pianoRoll.selectRandomMore"), [this] { runAction ("pianoRoll.selectRandomMore"); });
    menu.addItem (theme::mnemonic (tr ("Select odd (swung) notes"), 'o') + keyText ("pianoRoll.selectOddSteps"), [this] { runAction ("pianoRoll.selectOddSteps"); });
    menu.addSeparator();
    menu.addItem (tr ("Odd notes (every other one)"), [choose] { choose ([] (const Pattern& p, const std::vector<int>& t) { return notetools::selectOdd (p, t); }); });
    menu.addItem (tr ("Even notes"), [choose] {
        choose ([] (const Pattern& p, const std::vector<int>& t) { return notetools::invertSelection (t, notetools::selectOdd (p, t)); });
    });
    menu.addItem (tr ("Random (half of the notes)"), [choose] {
        const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt();
        choose ([seed] (const Pattern& p, const std::vector<int>& t) { return notetools::selectRandom (p, t, 0.5f, seed); });
    });
    menu.addItem (theme::mnemonic (tr ("Muted notes"), 'm'), [choose] { choose ([] (const Pattern& p, const std::vector<int>& t) { return notetools::selectMuted (p, t); }); });
    menu.addItem (tr ("Overlapping notes"), [choose] { choose ([] (const Pattern& p, const std::vector<int>& t) { return notetools::selectOverlapping (p, t); }); });
    menu.addItem (tr ("Stacked notes (hidden duplicates)"), [choose] { choose ([] (const Pattern& p, const std::vector<int>& t) { return notetools::selectStacked (p, t); }); });
    menu.addItem (theme::mnemonic (tr ("Same color as the selection"), 'c') + keyText ("pianoRoll.selectByColour"), [this] { runAction ("pianoRoll.selectByColour"); });
    menu.addSeparator();
    menu.addItem (tr ("Group the selected notes") + keyText ("pianoRoll.groupNotes"), selection.size() > 1, false, [this] { runAction ("pianoRoll.groupNotes"); });
    menu.addItem (tr ("Ungroup the selected notes") + keyText ("pianoRoll.ungroupNotes"), ! selection.empty(), false, [this] { runAction ("pianoRoll.ungroupNotes"); });
    // FL's last Select item, alone after a line (round 190mp, DE-71; capture 190mp A3.4): Magic lasso, no key, off
    menu.addSeparator();
    menu.addItem (tr ("Magic lasso"), true, EditorGlobals::get().pianoRollMagicLasso, [] {
        auto& g = EditorGlobals::get();
        g.pianoRollMagicLasso = ! g.pianoRollMagicLasso;
        if (g.onOptionsChanged != nullptr)
            g.onOptionsChanged();
    });
    // round 190qe (D2-PL9, LYNX's own): the selection a click replaced or cleared
    menu.addItem (tr ("Restore selection") + " (LYNX)" + keyText ("pianoRoll.restoreSelection"), selectionHistory.size() > 0, false,
                  [this] { runAction ("pianoRoll.restoreSelection"); });
    return menu;
}

// FL's Magic lasso over the notes (round 190mp, DE-71; core/MagicLasso.h, FL's Playlist rules of round 189g): with the
// option on, a loop drawn with the mouse (no button) around notes selects them (Shift / a second loop: as FL's decide)
void PianoRollComponent::feedMagicLasso (juce::Point<int> p, bool buttonDown)
{
    if (! EditorGlobals::get().pianoRollMagicLasso)
    {
        lassoPath.clear();
        return;
    }
    const auto grid = gridArea();
    const auto at = grid.getConstrainedPoint (p);
    const auto loop = lassoPath.move ({ (double) at.x, (double) at.y }, juce::Time::getMillisecondCounter(), buttonDown || ! grid.contains (p));
    if (loop.empty())
        return;
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<int> enclosed;
    std::vector<bool> enclosedSelected;
    for (const auto i : channelNotes())
    {
        const auto& n = notes[(std::size_t) i];
        const auto r = noteRect (n);
        if (! r.toNearestInt().intersects (grid))
            continue;
        if (magiclasso::rectInsidePolygon (loop, magiclasso::innerRect ({ (double) r.getX(), (double) r.getY(), (double) r.getRight(), (double) r.getBottom() })))
        {
            enclosed.push_back (i);
            enclosedSelected.push_back (isSelected (i));
        }
    }
    switch (magiclasso::decide (enclosed, juce::ModifierKeys::currentModifiers.isShiftDown(), (int) selection.size(), enclosedSelected))
    {
        case magiclasso::Result::select:
        {
            auto chosen = selection;
            for (const auto i : enclosed)
                if (std::find (chosen.begin(), chosen.end(), i) == chosen.end())
                    chosen.push_back (i);
            setSelection (chosen);
            lassoPath.clear();
            break;
        }
        case magiclasso::Result::zoomToSelection:
        {
            std::int64_t from = std::numeric_limits<std::int64_t>::max(), to = 0;
            for (const auto i : selection)
                if (i >= 0 && i < (int) notes.size())
                {
                    from = std::min (from, notes[(std::size_t) i].start);
                    to = std::max (to, notes[(std::size_t) i].start + notes[(std::size_t) i].length);
                }
            if (to > from)
                zoomToTicks ((double) from, (double) to);
            lassoPath.clear();
            break;
        }
        case magiclasso::Result::nothing:
            break;
    }
}

void PianoRollComponent::showKeyMenu (int key)
{
    const auto channel = engine.getSelectedChannel();
    if (channel < 0 || channel >= (int) engine.getSong().channels.size() || key < 0 || key > 127)
        return;
    const auto& labels = engine.getSong().channels[(std::size_t) channel].keyLabels;
    const auto current = labels.find (key);
    auto setLabels = [this, channel] (std::function<void (std::map<int, std::string>&)> edit) {
        engine.editSong ([channel, edit] (Song& s) {
            if (channel < (int) s.channels.size())
                edit (s.channels[(std::size_t) channel].keyLabels);
        });
        repaint();
    };

    juce::PopupMenu menu;
    menu.addSectionHeader (keyName (key));
    menu.addItem (tr ("Rename this key..."), [key, setLabels, text = current != labels.end() ? current->second : std::string()] {
        auto* window = new juce::AlertWindow (tr ("Key label"), tr ("The name shown on {0} for this channel", { keyName (key) }), juce::MessageBoxIconType::NoIcon);
        window->addTextEditor ("label", lynx::utf8text::toJuce (text));
        window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([window, key, setLabels] (int result) {
                                     if (result != 1)
                                         return;
                                     const auto label = window->getTextEditorContents ("label").trim().toStdString();
                                     setLabels ([key, label] (std::map<int, std::string>& l) {
                                         if (label.empty())
                                             l.erase (key);
                                         else
                                             l[key] = label;
                                     });
                                 }),
                                 true);
    });
    menu.addItem (tr ("Remove this key's label"), current != labels.end(), false,
                  [setLabels, key] { setLabels ([key] (std::map<int, std::string>& l) { l.erase (key); }); });
    menu.addSeparator();
    menu.addItem (tr ("Label the keys with the General MIDI drum map"), [setLabels] {
        setLabels ([] (std::map<int, std::string>& l) {
            for (int k = 35; k <= 81; ++k)
                if (const auto* name = notetools::generalMidiDrumName (k))
                    l[k] = name;
        });
    });
    menu.addItem (tr ("Remove all key labels of this channel"), ! labels.empty(), false,
                  [setLabels] { setLabels ([] (std::map<int, std::string>& l) { l.clear(); }); });
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void PianoRollComponent::updateChordReadout()
{
    auto keys = engine.heldInputKeys();
    if (keys.size() < 2)
    {
        keys.clear();
        const auto& notes = currentPattern (engine.getSong()).notes;
        for (auto i : selection)
            if (i >= 0 && i < (int) notes.size())
                keys.push_back (notes[(std::size_t) i].key);
    }
    const auto text = chordName (keys);
    if (chordLabel.getText() != text)
    {
        chordLabel.setText (text, juce::dontSendNotification);
        chordLabel.setInterceptsMouseClicks (text.isNotEmpty(), false); // (issue #523: empty, it is the window's drag strip)
    }
    updateChordBubble();
}

void PianoRollComponent::updateChordBubble()
{
    const auto now = juce::Time::getMillisecondCounter();
    if (selection != chordPanelSelection)
    {
        // the toolbar's chord panel follows the selection whether this bubble is on or not (FL: FUN_00d32da0)
        chordPanelSelection = selection;
        if (auto* helper = dynamic_cast<ChordHelperPanel*> (chordHelper.getComponent())) // (round 190mc: only while it is open)
            helper->refresh();
        if (onSelectedKeys)
        {
            const auto& notes = currentPattern (engine.getSong()).notes;
            std::vector<int> keys;
            for (auto i : selection)
                if (i >= 0 && i < (int) notes.size() && ! notes[(std::size_t) i].muted)
                    keys.push_back (notes[(std::size_t) i].key);
            onSelectedKeys (keys);
        }
    }
    if (! showChordName)
    {
        chordBubble.setVisible (false);
        chordBubbleSelection = selection;
        return;
    }
    if (selection != chordBubbleSelection)
    {
        // FL (FUN_00e5a850 → FUN_00d32da0, on every selection change): the different keys of the selected notes, muted
        // ones left out; 2 to 10 of them name a chord
        chordBubbleSelection = selection;
        const auto& notes = currentPattern (engine.getSong()).notes;
        std::vector<int> keys;
        for (auto i : selection)
            if (i >= 0 && i < (int) notes.size() && ! notes[(std::size_t) i].muted)
                keys.push_back (notes[(std::size_t) i].key);
        std::sort (keys.begin(), keys.end());
        keys.erase (std::unique (keys.begin(), keys.end()), keys.end());
        const auto text = keys.size() >= 2 && keys.size() <= 10 ? chordName (keys) : juce::String();
        if (text.isNotEmpty())
        {
            chordBubble.setText (text, juce::dontSendNotification);
            const auto font = chordBubble.getFont();
            const auto width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, text)) + 20;
            const auto grid = gridArea();
            chordBubble.setBounds (grid.getX() + 16, grid.getY() + 16, width, juce::roundToInt (font.getHeight()) + 10);
            chordBubble.setVisible (true);
            chordBubble.toFront (false);
            chordBubbleUntil = now + 2000; // (FL keeps its chord readout at least 2 s: FUN_00d32da0 +0xac)
        }
        else
            chordBubble.setVisible (false);
    }
    else if (chordBubble.isVisible() && now > chordBubbleUntil)
        chordBubble.setVisible (false);
}

// Round 190hr: the reference's grid menu [STR AGridContextMenu: Widest … Narrowest (adaptive), Fixed with its values,
// Triplet; DOC: Snap to Grid Ctrl+4, Fixed / Adaptive Ctrl+5]. Each pick changes this editor's grid at once.
juce::PopupMenu PianoRollComponent::liveGridMenu()
{
    const juce::Component::SafePointer<PianoRollComponent> safe (this);
    const auto change = [safe] (std::function<void (livegrid::Grid&)> fn) {
        return [safe, fn] {
            if (safe == nullptr)
                return;
            fn (safe->liveGrid);
            safe->resized();
            safe->repaint();
        };
    };
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Adaptive Grid"));
    for (int d = 0; d < livegrid::densityCount; ++d)
        menu.addItem (tr (livegrid::densityName (d)), true, ! liveGrid.fixed && liveGrid.density == d, change ([d] (livegrid::Grid& g) {
                          g.fixed = false;
                          g.density = d;
                          g.snap = true;
                      }));
    menu.addSectionHeader (tr ("Fixed Grid"));
    for (int i = 0; i < livegrid::fixedCount; ++i)
    {
        const auto f = livegrid::fixedValues[i];
        const auto text = f.den == 1 ? (f.num == 1 ? tr ("1 Bar") : tr ("{0} Bars", { juce::String (f.num) })) : juce::String (f.num) + "/" + juce::String (f.den);
        menu.addItem (text, true, liveGrid.fixed && liveGrid.fixedIndex == i, change ([i] (livegrid::Grid& g) {
                          g.fixed = true;
                          g.fixedIndex = i;
                          g.snap = true;
                      }));
    }
    menu.addSeparator();
    menu.addItem (tr ("Triplet Grid") + keyText ("pianoRoll.liveGridTriplet"), true, liveGrid.triplet, change ([] (livegrid::Grid& g) { g.triplet = ! g.triplet; }));
    menu.addItem (tr ("Snap to Grid") + keyText ("pianoRoll.liveGridSnap"), true, liveGrid.snap, change ([] (livegrid::Grid& g) { g.snap = ! g.snap; }));
    menu.addSeparator();
    menu.addItem (tr ("Narrow Grid") + keyText ("pianoRoll.liveGridNarrower"), true, false, change ([] (livegrid::Grid& g) { livegrid::narrower (g); }));
    menu.addItem (tr ("Widen Grid") + keyText ("pianoRoll.liveGridWider"), true, false, change ([] (livegrid::Grid& g) { livegrid::wider (g); }));
    menu.addSeparator();
    menu.addItem (tr ("Quantize") + keyText ("pianoRoll.liveQuantize"), onLiveQuantize != nullptr, false, [safe] { if (safe != nullptr && safe->onLiveQuantize != nullptr) safe->onLiveQuantize(); });
    menu.addItem (tr ("Quantize Settings...") + keyText ("pianoRoll.liveQuantizeSettings"), onLiveQuantizeSettings != nullptr, false, [safe] {
        if (safe != nullptr && safe->onLiveQuantizeSettings != nullptr)
            safe->onLiveQuantizeSettings();
    });
    return menu;
}

bool PianoRollComponent::runAction (const std::string& id)
{
    auto is = [&id] (const char* name) { return id == name; };

    // round 190hr: the reference's grid and quantize keys, only while docked in the Clip-launch detail view
    if (id.rfind ("pianoRoll.live", 0) == 0)
    {
        if (! liveGridOn())
            return false;
        if (is ("pianoRoll.liveGridNarrower")) livegrid::narrower (liveGrid);
        else if (is ("pianoRoll.liveGridWider")) livegrid::wider (liveGrid);
        else if (is ("pianoRoll.liveGridTriplet")) liveGrid.triplet = ! liveGrid.triplet;
        else if (is ("pianoRoll.liveGridSnap")) liveGrid.snap = ! liveGrid.snap;
        else if (is ("pianoRoll.liveGridFixed")) liveGrid.fixed = ! liveGrid.fixed;
        else if (is ("pianoRoll.liveQuantize") && onLiveQuantize != nullptr) onLiveQuantize();
        else if (is ("pianoRoll.liveQuantizeSettings") && onLiveQuantizeSettings != nullptr) onLiveQuantizeSettings();
        else
            return false;
        resized();
        repaint();
        return true;
    }
    // round 190zp-c (K-consistency ea7f32): the note operations and view switches keyPressed caught by their keys before
    if (const auto done = [this, &is] {
            const auto grid = gridTicks();
            const auto bar = engine.getSong().barTicks();
            if (is ("pianoRoll.delete")) deleteSelection();
            else if (is ("pianoRoll.glue"))
                runNamedOperation (undonames::Action::noteGlue, [] (Pattern& p, const std::vector<int>& t) { noteedit::join (p, t); return std::vector<int> {}; });
            else if (is ("pianoRoll.legato"))
                runNamedOperation (undonames::Action::noteLegato, [] (Pattern& p, const std::vector<int>& t) { noteedit::legato (p, t); return t; });
            else if (is ("pianoRoll.rotateLeft") || is ("pianoRoll.rotateRight"))
            {
                const auto steps = is ("pianoRoll.rotateRight") ? 1 : -1;
                runNamedOperation (undonames::Action::noteRotate, [grid, bar, steps] (Pattern& p, const std::vector<int>& t) { noteedit::rotate (p, t, grid, bar, steps); return t; });
            }
            else if (is ("pianoRoll.ghostNotes")) ghostButton.setToggleState (! ghostButton.getToggleState(), juce::sendNotificationSync);
            else if (is ("pianoRoll.ghostEditable"))
            {
                editGhosts = ! editGhosts;
                if (editGhosts && ! showGhosts)
                    ghostButton.setToggleState (true, juce::sendNotificationSync);
                repaint();
            }
            else if (is ("pianoRoll.resizeFromLeft")) toggleResizeFromLeft();
            else return false;
            return true;
        }(); done)
        return true;
    if (id == "pianoRoll.selectAll" || id == "pianoRoll.copy" || id == "pianoRoll.cut" || id == "pianoRoll.paste" || id == "pianoRoll.duplicate"
        || id == "pianoRoll.portamento" || id == "pianoRoll.deselect" || id == "pianoRoll.muteNotes" || id == "pianoRoll.unmuteNotes"
        || id == "pianoRoll.transposeUp" || id == "pianoRoll.transposeDown" || id == "pianoRoll.octaveUp" || id == "pianoRoll.octaveDown"
        || id == "pianoRoll.shiftLeft" || id == "pianoRoll.shiftRight")
        return editKeyAction (id); // (issue #327, round 190sj)
    // round 190tb (capture 190tb B3x, core/ArrowKeys.h): the arrows alone. FL scrolls the view — Up / Down three semitones,
    // Left / Right a few pixels — and the selection stays (Shift+arrows move it); the Clip-launch and Simple layouts, and
    // the LYNX extra, move the selection as before
    if (id == "pianoRoll.arrowUp" || id == "pianoRoll.arrowDown" || id == "pianoRoll.arrowLeft" || id == "pianoRoll.arrowRight")
    {
        if (! arrowkeys::plainScrolls (layoutstyle::current() == layoutstyle::Style::pattern))
            return editKeyAction (is ("pianoRoll.arrowUp") ? "pianoRoll.transposeUp" : is ("pianoRoll.arrowDown") ? "pianoRoll.transposeDown"
                                  : is ("pianoRoll.arrowLeft") ? "pianoRoll.shiftLeft" : "pianoRoll.shiftRight");
        if (is ("pianoRoll.arrowUp") || is ("pianoRoll.arrowDown"))
            glideBy (0.0, (is ("pianoRoll.arrowUp") ? -1.0 : 1.0) * arrowkeys::pianoRollRowsPerKey * rowHeight, true);
        else
            glideBy ((is ("pianoRoll.arrowLeft") ? -1.0 : 1.0) * arrowkeys::pianoRollPixelsPerKey / pixelsPerTick, 0.0, true);
        return true;
    }
    if (is ("pianoRoll.arpeggiate")) openNoteTool (NoteTool::arpeggiate);
    else if (is ("pianoRoll.strum")) openNoteTool (NoteTool::strum);
    else if (is ("pianoRoll.flip")) openNoteTool (NoteTool::flip);
    else if (is ("pianoRoll.randomise")) openNoteTool (NoteTool::randomise);
    else if (is ("pianoRoll.scaleLevels")) openNoteTool (NoteTool::scaleLevels);
    else if (is ("pianoRoll.limit")) openNoteTool (NoteTool::limit);
    else if (is ("pianoRoll.quantize")) openNoteTool (NoteTool::quantize);
    else if (is ("pianoRoll.chop")) openNoteTool (NoteTool::chop);
    else if (is ("pianoRoll.flam")) openNoteTool (NoteTool::flam);
    else if (is ("pianoRoll.claw")) openNoteTool (NoteTool::claw);
    else if (is ("pianoRoll.lfo")) openNoteTool (NoteTool::lfo);
    else if (is ("pianoRoll.articulate")) openNoteTool (NoteTool::articulate);
    else if (is ("pianoRoll.riffMachine")) openNoteTool (NoteTool::riffMachine);
    else if (is ("pianoRoll.chordProgression")) openNoteTool (NoteTool::chordProgression);
    else if (is ("pianoRoll.chordHelper")) openChordHelper();
    else if (is ("pianoRoll.runLastScript")) runLastScript();
    else if (is ("pianoRoll.zoomIn")) zoomAroundCentre (1.25);
    else if (is ("pianoRoll.zoomOut")) zoomAroundCentre (1.0 / 1.25);
    else if (is ("pianoRoll.zoom1")) zoomToBars (1);
    else if (is ("pianoRoll.zoom2")) zoomToBars (4);
    else if (is ("pianoRoll.zoom3")) zoomToBars (16);
    else if (is ("pianoRoll.zoomAll")) zoomAll();
    else if (is ("pianoRoll.zoomSelection")) zoomToSelection();
    else if (is ("pianoRoll.previousView")) previousView();         // round 190qe (D2-PL8)
    else if (is ("pianoRoll.restoreSelection")) restoreSelection(); // round 190qe (D2-PL9)
    else if (is ("pianoRoll.centrePlayhead")) centreOnPlayhead();
    else if (is ("pianoRoll.follow")) EditorGlobals::get().setFollowing (true, ! EditorGlobals::get().isFollowing (true));
    else if (is ("pianoRoll.eventPaneAlternate")) toggleEventPaneAlternate(); // FL's Shift+Enter (round 190fz)
    else if (is ("pianoRoll.quantizeStarts")) quantizeOperation (0);
    else if (is ("pianoRoll.quickQuantize")) quantizeOperation (1);
    else if (is ("pianoRoll.quantizeHalf")) quantizeOperation (2);
    else if (is ("pianoRoll.discardLengths")) discardLengths(); // FL's Shift+D (round 190tc)
    else if (is ("pianoRoll.shrinkToGrid"))
    {
        const auto grid = gridTicks();
        runOperation ([grid] (Pattern& p, const std::vector<int>& t) { noteedit::shrinkToGrid (p, t, grid); return t; });
    }
    else if (is ("pianoRoll.colourSelected")) colourSelection (noteColour);
    else if (is ("pianoRoll.selectByColour"))
    {
        // the colour of the selected note (FL: the selection's colour), else the current note colour
        const auto& notes = currentPattern (engine.getSong()).notes;
        selectByColour (! selection.empty() && selection.front() < (int) notes.size() ? notes[(std::size_t) selection.front()].colour : noteColour);
    }
    else if (is ("pianoRoll.invertSelection")) setSelection (notetools::invertSelection (channelNotes(), selection));
    else if (is ("pianoRoll.selectTimeAround")) selectTimeAroundSelection(); // round 190ta
    else if (is ("pianoRoll.timePrevious")) moveTimeSelection (-1);
    else if (is ("pianoRoll.timeNext")) moveTimeSelection (1);
    // round 168g: FL's View / Select / Stamp / Edit / File items
    else if (is ("pianoRoll.gridHighlights"))
    {
        gridHighlights = ! gridHighlights;
        if (EditorGlobals::get().onOptionsChanged)
            EditorGlobals::get().onOptionsChanged();
        repaint();
    }
    else if (is ("pianoRoll.backgroundWave")) setBackgroundWaveShown (! isBackgroundWaveShown());
    else if (is ("pianoRoll.songBarsRuler"))
    {
        songBarsRuler = ! songBarsRuler;
        if (EditorGlobals::get().onOptionsChanged)
            EditorGlobals::get().onOptionsChanged();
        repaint();
    }
    else if (is ("pianoRoll.stackedLanes")) // round 190on (P10): Settings › LYNX extras, the View menu
    {
        stackedLanesExtra = ! stackedLanesExtra;
        if (EditorGlobals::get().onOptionsChanged)
            EditorGlobals::get().onOptionsChanged();
        stackedLanesChanged();
    }
    else if (is ("pianoRoll.shiftSelectsInDraw"))
    {
        shiftSelectsInDraw = ! shiftSelectsInDraw;
        if (EditorGlobals::get().onOptionsChanged)
            EditorGlobals::get().onOptionsChanged();
        repaint();
    }
    else if (is ("pianoRoll.showChordName"))
    {
        showChordName = ! showChordName;
        chordBubbleSelection.clear(); // shows the current selection's chord at once
        if (EditorGlobals::get().onOptionsChanged)
            EditorGlobals::get().onOptionsChanged();
        updateChordBubble();
    }
    else if (is ("pianoRoll.selectRandomOne") || is ("pianoRoll.selectRandomMore"))
        setSelection (noteedit::selectRandomMore (currentPattern (engine.getSong()), channelNotes(), selection, is ("pianoRoll.selectRandomMore"),
                                                  (std::uint32_t) juce::Random::getSystemRandom().nextInt()));
    else if (is ("pianoRoll.selectOddSteps"))
        setSelection (noteedit::selectOddSteps (currentPattern (engine.getSong()), channelNotes(), selection, ticksPerStep));
    else if (is ("pianoRoll.stampNone")) chordBox.setSelectedId (1, juce::sendNotificationSync);
    else if (is ("pianoRoll.scaleSnap"))
    {
        if (scaleIndex() > 0) // (like its menu item and button: only with a scale chosen)
            setScaleSnap (! scaleSnap);
    }
    else if (is ("pianoRoll.insertSpace")) spaceOperation (0);
    else if (is ("pianoRoll.sliceInsertSpace")) spaceOperation (1);
    else if (is ("pianoRoll.deleteSpace")) spaceOperation (2);
    else if (is ("pianoRoll.trimSpace")) spaceOperation (3);
    else if (is ("pianoRoll.deleteAll")) deleteAllNotes();
    else if (is ("pianoRoll.insertControllerValue")) insertControllerValue();
    else if (is ("pianoRoll.importMidi") || is ("pianoRoll.openScore"))
    {
        // FL: Import MIDI and Open score share one file window (FUN_0120b340): .fsc, .mid or both
        const auto score = is ("pianoRoll.openScore");
        chooser = lynx::ui::makeFileChooser (score ? tr ("Open score") : tr ("Import MIDI"), juce::File(),
                                                       score ? "*.fsc;*.mid;*.midi" : "*.mid;*.midi");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe = juce::Component::SafePointer<PianoRollComponent> (this)] (const juce::FileChooser& fc) {
                                  if (safe != nullptr && fc.getResult().existsAsFile())
                                      safe->loadFile (fc.getResult());
                              });
    }
    else if (is ("pianoRoll.exportMidi"))
    {
        const auto& song = engine.getSong();
        const auto name = lynx::utf8text::toJuce (song.activePattern().name);
        chooser = lynx::ui::makeFileChooser (tr ("Export MIDI"), juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (name + ".mid"),
                                                       "*.mid");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe = juce::Component::SafePointer<PianoRollComponent> (this)] (const juce::FileChooser& fc) {
                                  auto file = fc.getResult();
                                  if (safe == nullptr || file == juce::File())
                                      return;
                                  if (! file.hasFileExtension ("mid;midi"))
                                      file = file.withFileExtension (".mid");
                                  juce::String error;
                                  if (! MidiFileIo::savePattern (safe->engine.getSong(), safe->engine.getSong().currentPattern, file, error))
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "MIDI", error);
                              });
    }
    else if (is ("pianoRoll.saveScore"))
    {
        const auto channel = engine.getSelectedChannel();
        const auto& song = engine.getSong();
        auto name = channel >= 0 && channel < (int) song.channels.size() ? lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name)
                                                                        : juce::String ("Score");
        chooser = lynx::ui::makeFileChooser (tr ("Save score as"),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (juce::File::createLegalFileName (name) + ".fsc"),
                                                       "*.fsc;*.mid");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe = juce::Component::SafePointer<PianoRollComponent> (this)] (const juce::FileChooser& fc) {
                                  auto file = fc.getResult();
                                  if (safe == nullptr || file == juce::File())
                                      return;
                                  if (! file.hasFileExtension ("fsc;mid;midi"))
                                      file = file.withFileExtension (".fsc");
                                  if (! safe->saveScore (file))
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save score as"),
                                                                              tr ("There are no notes to save, or the file could not be written."));
                              });
    }
    else if (is ("pianoRoll.copyMidiClipboard")) copyToMidiClipboard();
    else if (is ("pianoRoll.pasteMidiClipboard")) pasteFromMidiClipboard();
    else if (is ("pianoRoll.markerAdd")) editPatternMarker (markerKeyTick(), -1);
    else if (is ("pianoRoll.markerAuto"))
    {
        const auto tick = snap ((double) markerKeyTick(), true);
        if (std::none_of (currentPattern (engine.getSong()).markers.begin(), currentPattern (engine.getSong()).markers.end(),
                          [tick] (const Marker& m) { return m.tick == tick; })) // (FL keeps the marker there, no undo step)
            engine.editSong ([tick] (Song& s) { noteedit::addPatternAutoMarker (currentPattern (s), tick); });
        repaint();
    }
    else if (is ("pianoRoll.markerSignature")) addPatternSignatureByKey();
    else if (is ("pianoRoll.browseScores"))
    {
        if (onBrowseScores)
            onBrowseScores();
    }
    else if (is ("pianoRoll.groupNotes") || is ("pianoRoll.ungroupNotes"))
    {
        const auto target = selection;
        if (target.empty())
            return true;
        const auto group = is ("pianoRoll.groupNotes");
        editNotes ([&] (Pattern& p) {
            if (group)
                notetools::groupNotes (p, target);
            else
                notetools::ungroupNotes (p, target);
        });
        repaint();
    }
    else
        return false;

    return true;
}

void PianoRollComponent::wheelNoteProperty (int note, float deltaY, bool fine, juce::Point<int> mouse)
{
    // FL 2026 [SHOT round 166e]: the whole selection wherever the mouse is, else the one note
    const auto targets = note < 0 ? selection : std::vector<int> { note };
    if (targets.empty())
        return;
    const auto now = juce::Time::getMillisecondCounter();
    const auto newBurst = now - lastWheelEdit > 700; // one undo step per burst of wheel moves
    lastWheelEdit = now;
    // round 190td (item 72): FL's "piano roll increase / decrease velocity" (capture B6)
    engine.nameNextStep (laneId() != laneVelocity ? undonames::Action::noteProperties
                         : deltaY > 0.0f          ? undonames::Action::noteVelocityUp
                                                  : undonames::Action::noteVelocityDown);
    editNotes ([&] (Pattern& p) {
        for (auto i : targets)
        {
            auto& n = p.notes[(std::size_t) i];
            setLaneValue (n, (float) gesture::wheelStepValue (laneValue (n), deltaY, fine));
        }
        if (laneIsChance())
            notetools::spreadGroupChance (p, targets);
    }, newBurst);

    // hear it (FL previews the single note; the selection's nearest note too is LYNX's own, issue #16) and a single
    // note becomes the template for new notes (FL)
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto heard = note >= 0 ? note : noteedit::nearestNote (notes, targets, xToTick (mouse.x), yToKey (mouse.y), pixelsPerTick, rowHeight);
    if (heard < 0 || heard >= (int) notes.size())
        return;
    const auto& n = notes[(std::size_t) heard];
    if (note >= 0)
        noteTemplate.takeFrom (n);
    previewEdit (n.key, n.velocity);
    const auto serial = ++wheelPreviewSerial;
    juce::Timer::callAfterDelay (180, [safe = juce::Component::SafePointer<PianoRollComponent> (this), serial] {
        if (safe != nullptr && safe->wheelPreviewSerial == serial && safe->drag == Drag::none)
            safe->previewOff();
    });
}

void PianoRollComponent::zoomGlideFrame()
{
    if (! zoomGlide.step (pixelsPerTick, scrollTicks))
        return;
    updateScrollBars();
    zoomGlide.last = pixelsPerTick;
    repaint();
}

void PianoRollComponent::glideBy (double ticks, double pixels, bool immediate)
{
    if (! gliding)
    {
        glideX.jumpTo (scrollTicks);
        glideY.jumpTo (scrollY);
        gliding = true;
    }

    const auto grid = gridArea();
    glideX.target = juce::jlimit (0.0, juce::jmax (0.0, (double) viewLengthTicks() - grid.getWidth() / pixelsPerTick), glideX.target + ticks);
    glideY.target = juce::jlimit (0.0, juce::jmax (0.0, (double) rows.count * rowHeight - grid.getHeight()), glideY.target + pixels);
    if (immediate || ! ui::motion::enabled() || ! ui::motion::smoothView()) // (Animations off, or #501's switch: the wheel jumps)
    {
        scrollTicks = glideX.target;
        scrollY = (int) std::round (glideY.target);
        gliding = false;
        updateScrollBars();
        glideX.jumpTo (scrollTicks);
        glideY.jumpTo (scrollY);
        repaint();
        return;
    }
    vblank.start(); // the next frames at the display's refresh (round 190gv: no vertical blanks while still)
    glideFrame();
}

void PianoRollComponent::glideFrame()
{
    if (! gliding)
        return;

    // someone else moved the view (scroll bar, zoom, pan): the glide gives way
    if (std::abs (scrollTicks - glideX.current) > 1e-6 || std::abs ((double) scrollY - std::round (glideY.current)) > 0.5)
    {
        gliding = false;
        return;
    }

    scrollTicks = glideX.step (0.45, 0.5 / pixelsPerTick);
    scrollY = (int) std::round (glideY.step (0.45, 1.0));
    glideY.current = scrollY;
    updateScrollBars();
    glideX.current = scrollTicks; // the scroll bar may have clamped it
    gliding = glideX.isMoving() || glideY.isMoving();
    repaint();
}

// Round 190pm (research190oe P23, ui/TouchInput.h): Touch mode's gestures on the Piano roll. A long press on a note opens
// its properties (the Note inspector, as a double click; FL's right click deletes: that stays on the mouse's right button),
// in the grid elsewhere the Piano roll's menu, outside the grid the right click there; two fingers pan (Simple layout) and
// a pinch zooms the time around their centre.
void PianoRollComponent::touchLongPress (const juce::MouseEvent& rightClick)
{
    if (gridArea().contains (rightClick.getPosition()))
    {
        bool edge = false;
        if (const auto hit = noteAt (rightClick.x, rightClick.y, edge); hit >= 0)
        {
            const auto indices = isSelected (hit) ? selection : std::vector<int> { hit };
            const auto& n = currentPattern (engine.getSong()).notes[(std::size_t) hit];
            const auto area = juce::Rectangle<int> ((int) tickToX ((double) n.start), keyToY (n.key), juce::jmax (8, (int) (n.length * pixelsPerTick)), rowHeight);
            lastTouchActionForSnapshot = "note inspector " + juce::String (hit);
            if (! ui::showingForShots())
                showNoteInspector (engine, indices, hit, localAreaToGlobal (area));
            return;
        }
        lastTouchActionForSnapshot = "menu";
        if (! ui::showingForShots())
            customisedMoreMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (
            juce::Rectangle<int> (1, 1).withPosition (localPointToGlobal (rightClick.getPosition()))));
        return;
    }
    lastTouchActionForSnapshot = "right click";
    const juce::Component::SafePointer<PianoRollComponent> safe (this);
    mouseDown (rightClick);
    if (safe != nullptr)
        mouseUp (rightClick);
}

void PianoRollComponent::touchPan (float dx, float dy)
{
    settleViewGlide(); // (rollup 0.1.32 step 2: 190pm's touch gestures land 190qe's zoom glide first, as the wheel and pinch do)
    gliding = false;
    scrollTicks = juce::jmax (0.0, scrollTicks - (double) dx / pixelsPerTick);
    scrollY = juce::jlimit (0, juce::jmax (0, rows.count * rowHeight - gridArea().getHeight()), scrollY - juce::roundToInt (dy));
    updateScrollBars();
    repaint();
}

void PianoRollComponent::touchPinch (float scale, juce::Point<float> centre)
{
    settleViewGlide(); // (rollup 0.1.32 step 2: 190pm's touch gestures land 190qe's zoom glide first, as the wheel and pinch do)
    gliding = false;
    const auto anchorPixels = (double) juce::jmax (0.0f, centre.x - (float) keyboardWidth);
    const auto zoomed = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, pixelsPerTick * (double) scale);
    scrollTicks = gesture::zoomAnchored (scrollTicks, pixelsPerTick, zoomed, anchorPixels);
    pixelsPerTick = zoomed;
    updateScrollBars();
    repaint();
}

void PianoRollComponent::mouseMagnify (const juce::MouseEvent& e, float scale)
{
    settleViewGlide(); // (round 190qe: a zoom glide lands first)
    gliding = false;
    const auto factor = gesture::pinchZoomFactor (scale);
    if (e.mods.isAltDown()) // taller / shorter keys, keeping the key under the pointer in place
    {
        const auto key = yToKey (e.y);
        const auto offset = e.y - keyToY (key);
        const auto height = juce::jlimit (gesture::minKeyHeight, gesture::maxKeyHeight, juce::roundToInt (rowHeight * factor));
        rowHeight = height != rowHeight ? height : juce::jlimit (gesture::minKeyHeight, gesture::maxKeyHeight, rowHeight + (factor > 1.0 ? 1 : factor < 1.0 ? -1 : 0));
        scrollY = juce::jmax (0, rowFor (key) * rowHeight + offset - (e.y - headerHeight));
    }
    else
    {
        const auto anchorPixels = (double) juce::jmax (0, e.x - keyboardWidth);
        const auto zoomed = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, pixelsPerTick * factor);
        scrollTicks = gesture::zoomAnchored (scrollTicks, pixelsPerTick, zoomed, anchorPixels);
        pixelsPerTick = zoomed;
    }
    updateScrollBars();
    repaint();
}

PianoRollComponent::NoteOnScreen PianoRollComponent::firstVisibleNoteForSnapshot (int skip, juce::Point<int> near) const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto grid = gridArea().reduced (8);
    NoteOnScreen best;
    for (const auto i : channelNotes())
    {
        const auto& n = notes[(std::size_t) i];
        if (const auto r = noteRect (n).toNearestInt(); grid.contains (r) && i != skip)
        {
            if (skip < 0)
                return { i, r };
            if (best.index < 0 || r.getCentre().getDistanceFrom (near) < best.bounds.getCentre().getDistanceFrom (near))
                best = { i, r };
        }
    }
    return best;
}

// Issue #481 (round 190xm): FL's Target channel, right-click: the channel's instrument window (its plugin, or its channel
// settings for FL's own generators), the channel being edited ("All": the selected channel)
void PianoRollComponent::openTargetChannelInstrument()
{
    const auto channel = engine.getSelectedChannel();
    if (onOpenChannelInstrument && channel >= 0 && channel < (int) engine.getSong().channels.size())
        onOpenChannelInstrument (channel);
}

void PianoRollComponent::showToolModeMenu()
{
    drag = Drag::none;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    toolModeMenu (tools, [this] (EditTool t) { tools.setTool (t); }, mainMenu != nullptr ? mainMenu() : juce::PopupMenu())
        .showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void PianoRollComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& rawWheel)
{
    settleViewGlide(); // (round 190qe: a zoom glide lands first)
    const LaneScope laneScope (*this, stackedLaneAt (e.getPosition())); // (round 190on)
    const auto wheel = flmods::normalisedWheel (rawWheel); // Windows touchpads: pieces of a notch (round 170e)
    // FL's right-hold + wheel (round 190mp, DE-61; capture 190mp A3.3): each notch down picks the next tool to the right,
    // up the one to the left, stopping at the ends; the held press does nothing more (no erase stroke, no knife, nothing
    // on release)
    if (e.mods.isRightButtonDown() && ! e.mods.isLeftButtonDown() && ! e.mods.isMiddleButtonDown())
    {
        if (wheel.deltaY != 0.0f)
        {
            drag = Drag::none;
            tools.step (wheel.deltaY < 0.0f ? 1 : -1);
        }
        return;
    }
    const auto ctrl = flmods::ctrl (e.mods), alt = e.mods.isAltDown(), shift = e.mods.isShiftDown();
    const auto overGrid = gridArea().contains (e.getPosition()) || (velocityArea().contains (e.getPosition()) && clipLaneIndex() < 0); // (round 192c: over a clip's lane no note changes)

    // issue #254 (round 190ou): a notch of the horizontal wheel (a tilt wheel, a second wheel) moves the view 1.5 beats
    // sideways whatever the zoom, as in FL 2026 (a trackpad's swipe and Shift+wheel keep their own ways below)
    if (! ctrl && ! alt)
        if (const auto notch = gesture::horizontalWheelNotch (wheel.deltaX, wheel.deltaY, wheel.isSmooth, shift); notch != 0)
        {
            gliding = false;
            glideBy (notch * gesture::horizontalWheelBeats * ppq, 0.0);
            return;
        }

    // the wheel over the zoom wheel: one zoom level a notch (FL: the only wheel gesture of the vertical zoom)
    if (zoomWheelArea().contains (e.getPosition()))
    {
        if (wheel.deltaY != 0.0f)
        {
            const auto key = zoomAnchorKey();
            setRowHeightAround (rowHeight + (wheel.deltaY > 0 ? 2 : -2), key, keyToY (key) + rowHeight / 2);
        }
        return;
    }

    // Alt+wheel: the velocity (or the lane's property) of the selected notes wherever the mouse is, with nothing
    // selected of the note nearest to the mouse (FL 2026, round 166e); Ctrl+Alt: fine steps
    if (alt && ! shift && overGrid && wheel.deltaY != 0.0f)
    {
        auto note = -1;
        if (selection.empty())
        {
            note = hoverAt (e.getPosition()).note;
            if (note < 0)
                note = noteedit::nearestNote (currentPattern (engine.getSong()).notes, channelNotes(), xToTick (e.x), yToKey (e.y), pixelsPerTick,
                                              velocityArea().contains (e.getPosition()) ? 0.0 : rowHeight);
        }
        if (note >= 0 || ! selection.empty())
        {
            wheelNoteProperty (note, wheel.deltaY, ctrl, e.getPosition());
            return;
        }
    }

    if (shift && alt) // nudge the selection by the grid
    {
        if (wheel.deltaY != 0.0f && ! selection.empty())
        {
            const auto now = juce::Time::getMillisecondCounter();
            const auto newBurst = now - lastWheelEdit > 700;
            lastWheelEdit = now;
            const auto ticks = (wheel.deltaY > 0 ? 1 : -1) * gridTicks();
            engine.nameNextStep (undonames::Action::noteShift); // (round 190td: "piano roll shift note")
            editNotes ([this, ticks] (Pattern& p) {
                auto deltaTicks = ticks;
                auto deltaKeys = 0;
                noteedit::move (p, selection, deltaTicks, deltaKeys);
            }, newBurst);
            sortNotes();
        }
        return;
    }

    gliding = false;

    if (ctrl && alt)
    {
        // vertical zoom keeping the key under the mouse in place
        const auto key = yToKey (e.y);
        const auto offset = e.y - keyToY (key);
        rowHeight = juce::jlimit (gesture::minKeyHeight, gesture::maxKeyHeight, rowHeight + (wheel.deltaY > 0 ? 2 : -2));
        scrollY = juce::jmax (0, rowFor (key) * rowHeight + offset - (e.y - headerHeight));
    }
    else if (ctrl)
    {
        // zoom keeping the tick under the mouse in place (issue #276, round 190qr: with the LYNX extra "Zoom around the
        // song position", the playhead when it is in view)
        const auto anchorPixels = zoomanchor::anchorX (zoomanchor::atSongPosition() && playheadTick >= 0.0, (double) juce::jmax (0, e.x - keyboardWidth),
                                                       tickToX (playheadTick) - keyboardWidth, 0.0, (double) gridArea().getWidth());
        if (! wheel.isSmooth && ui::motion::enabled() && ui::motion::smoothView() && gesture::ZoomGlide::enabled()) // round 190wv (W4 P1); #501's switch
        {
            zoomGlide.aim (pixelsPerTick, gesture::wheelZoomFactor (wheel.deltaY, wheel.isSmooth), 2.0 / ticksPerStep, maxPixelsPerTick, anchorPixels);
            vblank.start();
            zoomGlideFrame(); // (the notch's first step now)
            return;
        }
        zoomGlide.active = false;
        const auto zoomed = juce::jlimit (2.0 / ticksPerStep, maxPixelsPerTick, pixelsPerTick * gesture::wheelZoomFactor (wheel.deltaY, wheel.isSmooth));
        scrollTicks = gesture::zoomAnchored (scrollTicks, pixelsPerTick, zoomed, anchorPixels);
        pixelsPerTick = zoomed;
    }
    else
    {
        // plain wheel: up/down (Shift: left/right); a horizontal wheel or trackpad swipe scrolls sideways
        const auto vertical = gesture::wheelScrollPixels (wheel.deltaY, wheel.isSmooth, 3.0 * rowHeight);
        const auto sideways = gesture::wheelScrollPixels (wheel.deltaX, wheel.isSmooth, 60.0);
        if (shift)
            glideBy (gesture::wheelScrollPixels (wheel.deltaY, wheel.isSmooth, 80.0) / pixelsPerTick, 0.0, wheel.isSmooth);
        else
            glideBy (sideways / pixelsPerTick, vertical, wheel.isSmooth); // a trackpad moves the view at once
        return;
    }

    updateScrollBars();
    repaint();
}

// --- keyboard ----------------------------------------------------------------

void PianoRollComponent::deleteSelection()
{
    if (selection.empty())
        return;

    const auto doomed = selection;
    fadeOut (doomed); // (issue #250)
    setSelection ({});
    editNotes ([&doomed] (Pattern& p) { noteedit::remove (p, doomed); });
}

void PianoRollComponent::fadeOut (const std::vector<int>& notes)
{
    // issue #250 (round 190oq): each deleted note in view leaves FL's ghost (nothing at all when Animations are off or
    // effects reduced: ui/DeleteFade.h)
    if (! ui::DeleteFade::enabled())
        return;
    const auto& pattern = currentPattern (engine.getSong());
    const auto grid = gridArea().toFloat();
    for (const auto i : notes)
        if (i >= 0 && i < (int) pattern.notes.size())
        {
            const auto& n = pattern.notes[(std::size_t) i];
            if (const auto r = noteRect (n); r.intersects (grid))
                deleteFade.add (r, theme::noteGroupColour (n.colour, n.velocity));
        }
}

void PianoRollComponent::paintOverChildren (juce::Graphics& g)
{
    deleteFade.paint (g, gridArea()); // (issue #250: nothing while no note is fading)
}

void PianoRollComponent::copySelection()
{
    clipboard = noteedit::copy (currentPattern (engine.getSong()), selectionOrAll());
    publishNotes();
}

// issue #232 stage 2 (round 190nz): the note clipboard also on the system clipboard, for another LYNX SHARE window
void PianoRollComponent::publishNotes()
{
    if (! windowclip::enabled() || clipboard.empty())
        return;
    crossclipboard::Payload copy;
    copy.kind = crossclipboard::Kind::notes;
    copy.notes = clipboard;
    windowclip::publish (std::move (copy));
}

// Pain point 26 (round 177d, LYNX's own; FL's ghost notes can only be looked at): the ghost notes on show (the other
// channels' notes in this pattern, and this channel's notes in the clips that play at the same time) go to the note
// clipboard, so Ctrl+V pastes them into the channel being edited, where they were drawn.
std::vector<Note> PianoRollComponent::visibleGhostNotes() const
{
    std::vector<Note> out;
    if (! showGhosts || allChannels)
        return out;
    const auto& song = engine.getSong();
    for (const auto& n : currentPattern (song).notes)
        if (! edits (n) && ghostShown (n.channel))
            out.push_back (n);
    for (const auto& n : polish::clipGhostNotes (song, song.currentPattern, engine.getSelectedChannel()))
        out.push_back (n);
    std::stable_sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    return out;
}

void PianoRollComponent::copyGhostNotes()
{
    auto ghosts = visibleGhostNotes();
    if (ghosts.empty())
        return;
    const auto count = (int) ghosts.size();
    clipboard = std::move (ghosts);
    publishNotes();
    ui::postHint ({ trKeys ("Copied {0} ghost notes: {1} pastes them into this channel", { juce::String (count), ui::keytext::action ("pianoRoll.paste") }) }, 2500);
}

void PianoRollComponent::paste()
{
    const AudioEngine::NamedEdit named (engine, undonames::Action::notePaste); // (round 190td: "piano roll paste", capture F5)
    // issue #232 (round 190nz): notes copied in another LYNX SHARE window paste here, on the channel being edited
    auto incoming = windowclip::incoming (crossclipboard::Kind::notes);
    if (incoming && ! incoming->notes.empty())
        clipboard = incoming->notes;
    else
        incoming.reset();
    if (clipboard.empty())
        return;

    // issue #211 (round 190mq): where the notes go depends on the layout (core/PastePlace.h): FL's rule in the Pattern
    // layout (the part of the pattern in view), Live's insert marker in Clip-launch, the playhead in Simple. Pasted
    // notes are selected, ready to drag.
    const auto offset = pasteOffset();
    std::vector<int> added;
    // ("All": each note keeps its channel; another window's notes go on the channel being edited)
    const auto channel = allChannels && ! incoming ? -1 : engine.getSelectedChannel();
    editNotes ([&added, channel, offset] (Pattern& p) {
        added = noteedit::paste (p, clipboard, offset, channel);
        notetools::regroup (p, added); // copies of grouped notes form groups of their own
    });
    setSelection (added);
    sortNotes();
    if (incoming)
        ui::postHint ({ windowclip::pastedFrom (*incoming) }, 2500);
}

std::int64_t PianoRollComponent::pasteOffset() const
{
    if (clipboard.empty())
        return 0;
    pasteplace::Where w;
    w.first = clipboard.front().start;
    for (const auto& n : clipboard)
        w.first = std::min (w.first, n.start);
    w.rulerMark = rulerMark;
    w.grid = gridTicks();
    w.viewFrom = (std::int64_t) std::max (0.0, scrollTicks);
    w.viewTo = (std::int64_t) xToTick (gridArea().getRight());
    if (timeFrom >= 0 && timeTo > timeFrom)
        w.selection = timeFrom;
    // the song position in this pattern (the playhead while it plays; stopped, where it would start)
    const auto& song = engine.getSong();
    const auto position = playheadTick >= 0.0 ? playheadTick
                                              : transportedit::patternPlayhead (song, song.currentPattern, engine.getTransport().positionTicks.load(),
                                                                                engine.patternLinearOrigin(), engine.patternPassTicks());
    if (position >= 0.0)
        w.position = snap (position, true);
    const auto rule = pasteplace::ruleFor (layoutstyle::current());
    const auto barAt = [&song, &markers = currentPattern (song).markers] (std::int64_t tick) { // (issue #504: its own signatures' bars)
        const auto b = metergrid::barAt (markers, song.meter(), tick);
        return pasteplace::Bar { b.tick, b.length };
    };
    return pasteplace::start (rule, w, barAt) - w.first;
}

void PianoRollComponent::duplicateSelection()
{
    // Issue #558 (round 192e, REA_rodada192e.md): FL's Ctrl+B. The copy starts where the last note ends, to the tick; with
    // a time selection every selected note moves by its length (nothing selected: the notes in it) and it moves on, so the
    // next Ctrl+B goes on from there. A copy that would hide on the notes already there goes one step further. The
    // Clip-launch layout keeps the whole bars it had.
    const auto live = layoutstyle::current() == layoutstyle::Style::clipLaunch;
    const auto next = live ? std::pair<std::int64_t, std::int64_t> { -1, -1 } : noteedit::movedTimeSelection (timeFrom, timeTo, 1);
    const auto source = next.first >= 0 && selection.empty() ? noteedit::notesInTime (currentPattern (engine.getSong()).notes, channelNotes(), timeFrom, timeTo)
                                                             : selectionOrAll();
    if (source.empty() || refuseFrozenEdit())
        return;

    std::vector<int> added;
    const auto meter = engine.getSong().meter();
    editNotes ([&] (Pattern& p) {
        added = live ? noteedit::duplicateBars (p, source, meter)
              : next.first >= 0 ? noteedit::duplicateBy (p, source, timeTo - timeFrom)
                                : noteedit::duplicateAfter (p, source);
        notetools::regroup (p, added);
    });
    if (next.first >= 0)
    {
        const auto fromAll = timeFromAll;
        setTimeSelection (next.first, next.second);
        timeFromAll = fromAll;
        playTimeSelection (true, true); // (always from its start: FL's FUN_00e43ea0)
    }
    setSelection (added);
    sortNotes();
}

void PianoRollComponent::quantizeOperation (int kind)
{
    const AudioEngine::NamedEdit named (engine, undonames::Action::noteQuantize); // (round 190td: "piano roll quick quantize")
    const auto grid = gridTicks();
    runOperation ([grid, kind] (Pattern& p, const std::vector<int>& t) {
        if (kind == 1)
            noteedit::quantizeFull (p, t, grid);
        else
            transportedit::quantizeNoteStarts (p, t, grid, kind == 2 ? 0.5 : 1.0);
        return t;
    });
}

void PianoRollComponent::nudge (std::int64_t ticks, int keys)
{
    if (selection.empty())
        return;
    // round 190td (item 72): FL names these "piano roll transpose note" / "piano roll shift note" (captures B3x)
    const AudioEngine::NamedEdit named (engine, keys != 0 ? undonames::Action::noteTranspose : undonames::Action::noteShift);

    // folded to the scale (round 166d): Up / Down step through the shown keys (an octave stays an octave)
    if (folded() && keys != 0 && std::abs (keys) < 12)
    {
        editNotes ([this, &ticks, keys] (Pattern& p) {
            auto noKeys = 0;
            noteedit::move (p, selection, ticks, noKeys);
            for (auto i : selection)
                if (i >= 0 && i < (int) p.notes.size())
                    p.notes[(std::size_t) i].key = rows.step (p.notes[(std::size_t) i].key, keys);
        });
    }
    else
    {
        if (keys == 1 || keys == -1) // snap to scale: up / down step along the scale (every selected note, issue #14)
            if (const auto scale = snapScale(); scale.active())
            {
                editNotes ([this, keys, scale] (Pattern& p) { scalesnap::moveBySteps (p, selection, keys, scale); });
                keys = 0;
                if (ticks == 0)
                {
                    sortNotes();
                    return;
                }
            }

        editNotes ([this, &ticks, &keys] (Pattern& p) { noteedit::move (p, selection, ticks, keys); });
    }

    if (keys != 0 && selection.size() == 1)
    {
        const auto& n = currentPattern (engine.getSong()).notes[(std::size_t) selection[0]];
        previewEdit (n.key, n.velocity);
        juce::Timer::callAfterDelay (150, [safe = juce::Component::SafePointer<PianoRollComponent> (this)] {
            if (safe != nullptr)
                safe->previewOff();
        });
    }

    sortNotes();
}

bool PianoRollComponent::keyForTests (const juce::KeyPress& key)
{
    if (handleKey (key))
        return true;
    static const keys::KeyMap defaults;
    const auto id = defaults.find (chordFromKeyPress (key), keys::Context::pianoRoll, false);
    return ! id.empty() && runAction (id);
}

bool PianoRollComponent::handleKey (const juce::KeyPress& key)
{
    // round 190im (R15): a key that changed the song is an edit by hand: Follow pauses (when that option is on)
    const juce::ScopeGuard followEdit { [this, before = engine.getPublishCount()] {
        EditorGlobals::get().pauseFollowIfEdited (EditorGlobals::FollowView::pianoRoll, before, engine.getPublishCount());
    } };
    const auto mods = key.getModifiers();
    const auto cmd = mods.isCommandDown();
    const auto alt = mods.isAltDown();
    const auto shift = mods.isShiftDown();
    const auto code = key.getKeyCode();
    const auto letter = keys::letterOfKeyCode (code); // (0 for F-keys, numpad, arrows: issue #12)
    const auto grid = gridTicks();

    // round 190hr: the Clip-launch layout's docked editor takes the reference's grid keys (Ctrl+1…5) and Quantize
    // (Ctrl+U / Ctrl+Shift+U) before the FL editor's own (FL's Ctrl+U chop stays in the Pattern layout)
    if (liveGridOn() && cmd && ! alt)
    {
        const char* live = nullptr;
        if (letter == 'U')
            live = shift ? "pianoRoll.liveQuantizeSettings" : "pianoRoll.liveQuantize";
        else if (! shift && code >= '1' && code <= '5')
        {
            static constexpr const char* gridKeys[] { "pianoRoll.liveGridNarrower", "pianoRoll.liveGridWider", "pianoRoll.liveGridTriplet",
                                                     "pianoRoll.liveGridSnap", "pianoRoll.liveGridFixed" };
            live = gridKeys[code - '1'];
        }
        if (live != nullptr && runAction (live))
            return true;
    }

    // (issue #219, round 190ng: Backspace's snap on / off is the key map's playlist.snapToggle / pianoRoll.snapToggle now, so it
    // can be given another key)

    // (round 190zp-c, K-consistency ea7f32: Del, Ctrl+G, Ctrl+L, Ctrl+Shift+Left / Right, Alt+V, Ctrl+Alt+V and Ctrl+Alt+Home
    // are the key map's pianoRoll.delete / glue / legato / rotateLeft / rotateRight / ghostNotes / ghostEditable /
    // resizeFromLeft now, so a remap moves the key and the menus' captions; runAction does them)

    if (code == juce::KeyPress::escapeKey)
    {
        // (issue #217, round 190ng: an Esc with nothing selected is left to the main window, which closes the Piano roll as FL)
        // (round 190td, D1: with "Esc clears the selection first" off, the selection stays and the Piano roll closes, as FL)
        if (! escclose::clearsSelection (! selection.empty() || timeFrom >= 0, escclose::clearsSelectionFirst(), escclose::enabled(),
                                         layoutstyle::current() == layoutstyle::Style::pattern))
            return false;
        setSelection ({});
        setTimeSelection (-1, -1);
        return true;
    }


    // quick note operations: one undo step each, on the selection (or all notes). The quantize ones are key map
    // actions (pianoRoll.quickQuantize / quantizeStarts / quantizeHalf) so they can be reassigned.
    if (cmd && ! shift && ! alt && letter == 'U') // (round 190rw: Ctrl+Shift+U is the key map's pianoRoll.liveQuantizeSettings)
    {
        runNamedOperation (undonames::Action::noteChop, [grid] (Pattern& p, const std::vector<int>& t) { return noteedit::chop (p, t, grid); });
        return true;
    }


    // (Shift+D: the key map's pianoRoll.discardLengths, FL's; Shrink to grid is pianoRoll.shrinkToGrid with no key, round 190tc)


    // (the tools and the other single letters are key map actions now: runKeyAction, issue #12; issue #327, round 190sj:
    // Ctrl+A / C / X / V / B / P / D, Alt+M, Shift+Alt+M and the arrows too, editKeyAction)
    return false;
}

// Issue #327 (round 190sj): the F1 sheet's editing keys, key-map actions now (Manage shortcuts lists them, a remap reaches
// them); before, handleKey caught the keys themselves. False when there is nothing to do (the arrows without a selection),
// so the key goes on as before.
bool PianoRollComponent::editKeyAction (const std::string& id)
{
    const juce::ScopeGuard followEdit { [this, before = engine.getPublishCount()] {
        EditorGlobals::get().pauseFollowIfEdited (EditorGlobals::FollowView::pianoRoll, before, engine.getPublishCount());
    } };
    auto is = [&id] (const char* name) { return id == name; };
    if (is ("pianoRoll.selectAll")) selectAllWithTime();
    else if (is ("pianoRoll.copy")) copySelection();
    else if (is ("pianoRoll.cut"))
    {
        // round 190rw (Q1): with nothing selected FL 2026 cuts all of the channel's notes (checked live); LYNX copied them
        // all and deleted none
        const auto doomed = selectionOrAll();
        copySelection();
        setSelection (doomed);
        deleteSelection();
    }
    else if (is ("pianoRoll.paste")) paste();
    else if (is ("pianoRoll.duplicate")) duplicateSelection();
    else if (is ("pianoRoll.portamento")) togglePorta();
    else if (is ("pianoRoll.deselect"))
    {
        setSelection ({});
        setTimeSelection (-1, -1);
        rulerMark = -1;
    }
    else if (is ("pianoRoll.muteNotes") || is ("pianoRoll.unmuteNotes"))
    {
        // FL's editor keys (ShortcutsModule EEMuteAction / EEUnmuteAction, round 167j): Alt+M mutes, Shift+Alt+M unmutes
        auto mute = is ("pianoRoll.muteNotes");
        // issue #249 (round 190oq, LYNX extra, off = FL): Alt+M on notes that are all muted unmutes them
        if (mute && mutekeys::toggles())
        {
            const auto& notes = currentPattern (engine.getSong()).notes;
            const auto target = selectionOrAll();
            mute = target.empty() || ! std::all_of (target.begin(), target.end(), [&notes] (int i) {
                return i >= 0 && i < (int) notes.size() && notes[(std::size_t) i].muted;
            });
        }
        setNotesMuted (mute);
    }
    else
    {
        // FL's editor arrow keys (EEShiftU/D, EEShiftU12/D12, EEShiftL/R): a semitone, an octave, one grid step
        const auto keys = is ("pianoRoll.transposeUp") ? 1 : is ("pianoRoll.transposeDown") ? -1
                        : is ("pianoRoll.octaveUp") ? 12 : is ("pianoRoll.octaveDown") ? -12 : 0;
        const auto steps = is ("pianoRoll.shiftRight") ? 1 : is ("pianoRoll.shiftLeft") ? -1 : 0;
        if ((keys == 0 && steps == 0) || selection.empty())
            return false;
        nudge (steps * gridTicks(), keys);
    }
    return true;
}

bool PianoRollComponent::runKeyAction (const std::string& id)
{
    for (const auto& t : editTools())
        if (t.tool != EditTool::slip && id == "pianoRoll.tool." + std::string (editToolId (t.tool)))
        {
            tools.setTool (t.tool);
            return true;
        }

    if (id == "pianoRoll.slide") slideButton.setToggleState (! slideButton.getToggleState(), juce::dontSendNotification);
    else if (id == "pianoRoll.porta") portaButton.setToggleState (! portaButton.getToggleState(), juce::dontSendNotification); // (issue #523: FL's O)
    else if (id == "pianoRoll.previousChannel") stepChannel (-1, false);
    else if (id == "pianoRoll.nextChannel") stepChannel (1, false);
    else if (id == "pianoRoll.previousChannelWithNotes") stepChannel (-1, true);
    else if (id == "pianoRoll.nextChannelWithNotes") stepChannel (1, true);
    else return false;
    return true;
}

// round 190zp-c (K-docs 7d9424): the ghost notes button's help names the key map's current keys (Alt+V, Ctrl+Alt+V by default)
void PianoRollComponent::refreshGhostKeys (const std::function<juce::String (const std::string&)>& keyOf)
{
    const auto show = keyOf ("pianoRoll.ghostNotes"), edit = keyOf ("pianoRoll.ghostEditable");
    ghostButton.setTooltip (tr ("Ghost notes: show the other channels' notes ({0}) and, outlined, this channel's notes in the clips playing at the same "
                                "time; double right-click one to edit its channel; {1} makes them editable",
                                { show.isNotEmpty() ? show : tr ("(none)"), edit.isNotEmpty() ? edit : tr ("(none)") }));
    ui::setQuickTip (ghostButton, tr ("Ghost notes"), show); // (issue #393: setQuickTip writes it as the platform does)
}

void PianoRollComponent::refreshToolKeys (const std::function<juce::String (const std::string&)>& keyOf)
{
    refreshGhostKeys (keyOf);
    tools.refreshKeys ([&keyOf] (EditTool t) { return keyOf ("pianoRoll.tool." + std::string (editToolId (t))); });
    // round 179a: the slide toggle is only an icon, so its tips name its key the way the tool buttons do
    const auto slideKey = keyOf ("pianoRoll.slide");
    slideButton.setTooltip (tr ("New notes are \"slide\" notes: the currently sounding note glides to them (808 glide)")
                            + (slideKey.isNotEmpty() ? " (" + slideKey + ")" : juce::String()));
    ui::setQuickTip (slideButton, tr ("Slide notes"), slideKey);
    const auto portaKey = keyOf ("pianoRoll.porta");
    portaButton.setTooltip (tr ("New notes are \"porta\" notes: they glide from the note before them (portamento)")
                            + (portaKey.isNotEmpty() ? " (" + portaKey + ")" : juce::String()));
    ui::setQuickTip (portaButton, tr ("Porta notes"), portaKey);
}

juce::PopupMenu PianoRollComponent::midiMenu()
{
    juce::PopupMenu menu;
    menu.addItem (tr ("Import .mid into this channel...") + keyText ("pianoRoll.importMidi"), [this] { runAction ("pianoRoll.importMidi"); });
    menu.addItem (tr ("Export pattern as .mid...") + keyText ("pianoRoll.exportMidi"), [this] { runAction ("pianoRoll.exportMidi"); });
    return menu;
}

void PianoRollComponent::importMidi (const midiimport::ParsedMidi& midi, const juce::String& name)
{
    // FL's "Import MIDI data" window with Blend (REA round 146b): which tracks / channels / controller
    auto& remembered = channelMidiImportOptions(); // (round 190qj: shared with the Channel rack's drop)
    juce::Component::SafePointer<PianoRollComponent> safe (this);
    showMidiImportDialog (name, midi, remembered, true, [safe, midi] (const midiimport::Options& o) {
        channelMidiImportOptions() = o;
        if (safe == nullptr)
            return;
        std::vector<int> added;
        std::string err;
        const auto channel = safe->engine.getSelectedChannel();
        safe->engine.editSong ([&] (Song& s) {
            const auto pattern = s.currentPattern;
            const auto endBefore = pattern >= 0 && pattern < (int) s.patterns.size() ? notesEnd (s.patterns[(std::size_t) pattern]) : 0;
            added = midiimport::importIntoChannel (s, channel, midi, o, err);
            if (pattern >= 0 && pattern < (int) s.patterns.size()) // (round 190ra: a set length takes the imported notes too)
                growSetLengthToNotes (s.patterns[(std::size_t) pattern], endBefore, s.barTicks());
        });
        if (added.empty())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "MIDI", lynx::utf8text::toJuce (err));
            return;
        }
        safe->knownNoteCount = currentPattern (safe->engine.getSong()).notes.size();
        safe->setSelection (added);
        safe->scrollToNotes();
        safe->repaint();
    });
}

// --- other -------------------------------------------------------------------

void PianoRollComponent::scrollBarMoved (juce::ScrollBar* bar, double start)
{
    if (bar == &hBar)
        scrollTicks = start;
    else
        scrollY = (int) start;

    repaint();
}

std::vector<PianoRollComponent::NoteKey> PianoRollComponent::keysInOrder() const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<NoteKey> keys;
    keys.reserve (notes.size());
    for (const auto& n : notes)
        keys.push_back ({ n.channel, n.key, n.start, n.length });
    return keys;
}

void PianoRollComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    struct SyncAtEnd // (round 190zp-c: the screen reader's note stand-ins follow; nothing without a reader)
    {
        PianoRollComponent& roll;
        ~SyncAtEnd() { roll.syncA11yNotes(); }
    } syncAtEnd { *this };
    // pattern/channel switched or the pattern changed externally (undo, another window): the selection no longer applies
    const auto& song = engine.getSong();
    const auto count = currentPattern (song).notes.size();

    // round 190rs (G-31, 190rl FIX-LIST 12): over an undo / redo the selection is found again by content — the notes are
    // re-sorted after a move, so by index it lit up other notes
    if (engine.getSongStamp() != knownKeysStamp)
    {
        auto now = keysInOrder();
        // round 190td (item 75): FL 2026 shows the notes an undo brought back selected (capture 190td F2a)
        if (engine.getHistoryStepStamp() > knownKeysStamp && knownKeysStamp != 0 && drag == Drag::none
            && (! selection.empty() || now.size() > knownKeys.size()) && song.currentPattern == knownPattern
            && engine.getSelectedChannel() == knownChannel)
        {
            auto kept = selkeep::remap (knownKeys, selection, now, true);
            const auto& notes = currentPattern (song).notes; // (only notes this view edits: another channel's stay unselected)
            kept.erase (std::remove_if (kept.begin(), kept.end(), [&] (int i) { return i < 0 || i >= (int) notes.size() || ! edits (notes[(std::size_t) i]); }),
                        kept.end());
            setSelection (kept);
            knownNoteCount = count;
        }
        knownKeys = std::move (now);
        knownKeysStamp = engine.getSongStamp();
    }

    // round 192e: a range that plays ends with its project; Song mode left: playback goes on at the range's start (FL)
    if (const auto open = engine.getOpenCount(); std::exchange (knownOpenCount, open) != open)
    {
        setTimeSelection (-1, -1);
        if (clipLaneIndex() >= 0) // (round 192c: the clip shown was the other project's)
            laneBox.setSelectedId (lastNoteLane, juce::dontSendNotification);
    }
    if (const auto mode = (int) song.mode; std::exchange (knownMode, mode) != mode && song.mode == PlayMode::pattern && timeFrom >= 0)
        playTimeSelection (true, true);

    if (song.currentPattern != knownPattern || engine.getSelectedChannel() != knownChannel || count != knownNoteCount)
    {
        if (engine.getSelectedChannel() != knownChannel)
        {
            stopListening();
            if (knownChannel >= 0)
                allChannels = false; // another channel picked (Channel Rack, keys): back to it alone
        }

        if (song.currentPattern != knownPattern)
        {
            // FL keeps the time selection for the next pattern (tried live, round 192e); the Clip-launch layout does not
            if (layoutstyle::current() == layoutstyle::Style::clipLaunch)
                timeFrom = timeTo = -1;
            rulerMark = -1;
        }
        knownPattern = song.currentPattern;
        knownChannel = engine.getSelectedChannel();
        knownNoteCount = count;

        if (drag == Drag::none)
            selection.clear();
    }

    followButton.setToggleState (EditorGlobals::get().isFollowing (true), juce::dontSendNotification);
    syncPadRows();
    refreshChannelBox();
    rebuildLaneBox();
    updateScrollBars();
    repaint();
}

std::optional<AutomationTarget> PianoRollComponent::eventLaneTarget() const
{
    const auto k = laneId() - eventLaneIdBase;
    if (k >= 0 && k < (int) eventTargets.targets.size())
        return eventTargets.targets[(std::size_t) k];
    return std::nullopt;
}

void PianoRollComponent::rebuildLaneBox (std::optional<AutomationTarget> shown, bool force)
{
    // the pattern's event lanes, plus the one shown (it may have no events yet)
    const auto channel = engine.getSelectedChannel();
    const auto asked = shown.has_value();
    if (! shown)
    {
        shown = eventLaneTarget();
        // round 192c: the lane shows "the channel's Volume" (Panning, Pitch): another channel picked, that one's
        if (shown && channel != laneListChannel && shown->index == laneListChannel && lanetargets::ofChannel (*shown))
            shown->index = channel;
    }
    laneListChannel = channel;
    std::vector<AutomationTarget> kept;
    if (shown)
        kept.push_back (*shown);
    for (const auto& l : stacked) // (round 190on: the stacked lanes' targets too, even with no event yet)
        if (l->spec.target)
            kept.push_back (*l->spec.target);
    auto targets = lanetargets::list (engine.getSong(), currentPattern (engine.getSong()), channel, recentTargets, kept);
    // round 192c: the automation clips over the pattern's place; the one shown stays in the list where it does not play
    std::optional<rollclips::Lane> clipShown;
    if (const auto k = clipLaneIndex(); k >= 0 && ! asked)
        clipShown = clipLanes[(std::size_t) k];
    auto lanes = rollclips::lanesAt (engine.getSong(), clipLanePlace());
    int clipAt = -1;
    if (clipShown)
    {
        const auto now = rollclips::find (engine.getSong(), *clipShown);
        const auto it = std::find_if (lanes.begin(), lanes.end(), [now] (const rollclips::Lane& l) { return l.automation == now; });
        if (now >= 0)
            clipAt = (int) (it - lanes.begin());
        if (now >= 0 && it == lanes.end())
            lanes.push_back (rollclips::laneOf (engine.getSong(), {}, now));
    }
    const auto listed = [] (const rollclips::Lane& a, const rollclips::Lane& b) { return a.uid == b.uid && a.automation == b.automation && a.name == b.name && a.target == b.target; };
    if (targets == eventTargets && lanes.size() == clipLanes.size() && std::equal (lanes.begin(), lanes.end(), clipLanes.begin(), listed) && ! force)
        return;

    eventTargets = std::move (targets);
    clipLanes = std::move (lanes);
    const auto previous = laneBox.getSelectedId();
    const auto name = laneBox.getText();
    laneBox.clear (juce::dontSendNotification);
    addNoteLanes();
    addEventItems (laneBox);
    if (! clipLanes.empty())
        laneBox.addSectionHeading (tr ("Automation clips"));
    for (int k = 0; k < (int) clipLanes.size(); ++k)
        laneBox.addItem (clipLanes[(std::size_t) k].name.empty() ? tr ("Automation clip") : lynx::utf8text::toJuce (clipLanes[(std::size_t) k].name), clipLaneIdBase + k);
    if (previous >= 1 && previous <= laneLast)
        lastNoteLane = previous;
    auto id = clipAt >= 0 ? clipLaneIdBase + clipAt : lastNoteLane;
    if (shown)
        id = eventLaneIdBase + juce::jmax (0, eventTargets.find (*shown));
    laneBox.setSelectedId (id, juce::dontSendNotification);
    if (laneBox.getText() != name && (eventLaneTarget() || clipLaneIndex() >= 0)) // (round 192c: another channel's name: the chooser's width follows it)
        resized();
    rebuildStackedBoxes(); // (round 190on: their lists hold the same event lanes)
}

// Round 192c (Discussion 534): FL's sections, core/LaneTargets.h
void PianoRollComponent::addEventItems (juce::ComboBox& box)
{
    int k = 0;
    const auto section = [&] (const char* heading, int count) {
        if (count > 0)
            box.addSectionHeading (tr (heading));
        for (const auto end = k + count; k < end; ++k)
            box.addItem (describeAutomationTarget (engine, eventTargets.targets[(std::size_t) k]), eventLaneIdBase + k);
    };
    section (TR_NOOP ("Channel controls"), eventTargets.channel);
    section (TR_NOOP ("Pattern events"), eventTargets.pattern);
    section (TR_NOOP ("Recent controls"), eventTargets.recent);
}

// as the list opens: the controls moved last, and the names as they are now
void PianoRollComponent::refreshLaneList()
{
    recentTargets.clear();
    for (const auto which : { 0, 1 })
        if (const auto t = engine.getLastTweaked (which))
            recentTargets.push_back (*t);
    rebuildLaneBox (std::nullopt, true);
}

void PianoRollComponent::showEventLane (const AutomationTarget& target)
{
    rebuildLaneBox (target, true);
    repaint();
}

void PianoRollComponent::drawEvents (int fromX, int toX, int y, bool erase)
{
    const auto target = eventLaneTarget();
    if (! target)
        return;
    const auto lane = velocityArea();
    const auto value = juce::jlimit (0.0f, 1.0f, (float) (lane.getBottom() - 2 - y) / (float) (lane.getHeight() - 8));
    const auto step = std::max<std::int64_t> (1, gridTicks());
    const auto t0 = std::max<std::int64_t> (0, (std::int64_t) std::floor (xToTick (juce::jmin (fromX, toX)) / (double) step) * step);
    const auto t1 = std::max (t0 + step, (std::int64_t) std::floor (xToTick (juce::jmax (fromX, toX)) / (double) step) * step + step);
    const auto pattern = engine.getSong().currentPattern;
    engine.editSong ([&] (Song& s) {
        if (pattern < 0 || pattern >= (int) s.patterns.size())
            return;
        auto& p = s.patterns[(std::size_t) pattern];
        if (erase)
        {
            if (auto* l = eventedit::findLane (p, *target))
                eventedit::erase (*l, t0, t1);
            eventedit::removeEmptyLanes (p);
        }
        else
            eventedit::fill (eventedit::laneFor (p, *target), t0, t1, value, step);
    });
    repaint (velocityArea());
}

NoteMask PianoRollComponent::soundingNow() const
{
    if (! allChannels)
        return engine.soundingKeys (engine.getSelectedChannel());
    // "All": every channel with notes in this pattern
    NoteMask all {};
    const auto& song = engine.getSong();
    std::vector<char> seen (song.channels.size(), 0);
    for (const auto& n : currentPattern (song).notes)
        if (n.channel >= 0 && n.channel < (int) seen.size() && ! seen[(std::size_t) n.channel])
        {
            seen[(std::size_t) n.channel] = 1;
            const auto k = engine.soundingKeys (n.channel);
            all[0] |= k[0], all[1] |= k[1];
        }
    if (const auto selected = engine.getSelectedChannel(); selected >= 0 && selected < (int) seen.size() && ! seen[(std::size_t) selected])
    {
        const auto k = engine.soundingKeys (selected);
        all[0] |= k[0], all[1] |= k[1];
    }
    return all;
}

void PianoRollComponent::timerCallback()
{
    // round 192c: the lane of an automation clip follows the song position into the pattern's next clip (nothing else asks)
    if (laneBox.getSelectedId() >= clipLaneIdBase && drag == Drag::none)
        if (const auto place = clipLanePlace(); ! (place == shownPlace))
        {
            shownPlace = place;
            repaint (velocityArea());
        }

    if (holdRing && hold != Hold::none) // round 190mr (DE-63): the hold ring grows
        repaint (holdRingArea());
    if (channelBox.getSelectedId() != (allChannels ? allChannelsId : engine.getSelectedChannel() + 1))
        refreshChannelBox();
    updateChordReadout();

    // round 190pf (P13): the rows follow the Chord lane's chord at the song position (a check of two ints per tick)
    if (chordlane::pianoRollHighlight())
    {
        const auto& song = engine.getSong();
        const auto now = song.chords().empty() ? chordlane::Highlight {}
                                               : chordlane::highlightAt (song, (std::int64_t) engine.getTransport().positionTicks.load());
        if (now != shownChord)
        {
            shownChord = now;
            repaint();
        }
    }
    else if (shownChord.root >= 0)
    {
        shownChord = {};
        repaint();
    }

    // the keys the channel plays light up on the keyboard (song, pattern, typing keyboard, MIDI)
    if (const auto lit = isShowing() ? soundingNow() : NoteMask {}; lit != litKeys)
    {
        litKeys = lit;
        repaint (0, headerHeight, keyboardWidth, getHeight() - headerHeight);
    }

    if (const bool playing = engine.getTransport().playing.load(); playButton.getToggleState() != playing)
    {
        playButton.setIcon (playing ? Icon::pause : Icon::play); // (issue #560)
        playButton.setToggleState (playing, juce::dontSendNotification);
    }
}

// round 190ip: the playhead as paint() draws it (the line in the grid, the triangle in the ruler), for the GPU overlay
void PianoRollComponent::paintPlayheadAt (juce::Graphics& g, float x)
{
    const auto grid = gridArea();
    g.setColour (theme::colour::playhead);
    {
        juce::Graphics::ScopedSaveState state (g);
        if (g.reduceClipRegion (grid))
            g.drawVerticalLine ((int) x, (float) grid.getY(), (float) grid.getBottom());
    }
    juce::Graphics::ScopedSaveState state (g);
    if (g.reduceClipRegion (juce::Rectangle<int> (keyboardWidth, rulerTop, grid.getWidth(), timelineHeight)))
    {
        juce::Path tri;
        tri.addTriangle (x - 5, (float) rulerTop, x + 5, (float) rulerTop, x, (float) rulerTop + 8);
        g.fillPath (tri);
    }
}

ui::MotionOverlay::Mark PianoRollComponent::playheadMark() const
{
    const auto grid = gridArea();
    ui::MotionOverlay::Mark m;
    m.x = (float) tickToX (playheadTick);
    m.extent = juce::Rectangle<int>::leftTopRightBottom (-7, rulerTop, 7, grid.getBottom());
    m.clip = juce::Rectangle<int>::leftTopRightBottom (grid.getX(), rulerTop, grid.getRight(), grid.getBottom());
    m.look = ((std::uint64_t) (std::uint32_t) theme::colour::playhead.getARGB() << 32) ^ ((std::uint64_t) (std::uint32_t) grid.getY() << 20)
             ^ (std::uint64_t) (std::uint32_t) grid.getHeight() ^ ((std::uint64_t) (std::uint32_t) keyboardWidth << 44);
    return m;
}

juce::Rectangle<int> PianoRollComponent::playheadColumn (double tick) const
{
    return tick >= 0.0 ? juce::Rectangle<int> ((int) tickToX (tick) - 7, 0, 14, getHeight()) : juce::Rectangle<int>();
}

bool PianoRollComponent::playheadFrame (double nowMs)
{
    const auto feel = feelFrame (nowMs); // round 190qe: the edge scroll of a drag, the zoom glide
    auto& transport = engine.getTransport();
    auto tick = -1.0;
    const auto playing = transport.playing.load();
    // round 190im (R15): a scroll by hand while playing (sideways, same zoom, not by Follow) pauses Follow
    auto& globals = EditorGlobals::get();
    globals.noteTransport (playing);
    if (playing && scrollTicks != followSeenScroll && pixelsPerTick == followSeenZoom)
        globals.pauseFollowForScroll (EditorGlobals::FollowView::pianoRoll);
    followSeenScroll = scrollTicks;
    followSeenZoom = pixelsPerTick;

    // the playhead shows while the edited pattern plays: Pattern mode, or a clip of it in Song mode (round 162);
    // stopped in Step edit too (round 170e5): it is where the next played note goes (FL enters step-edit notes at the
    // song position, which it draws in the Piano roll), and it moves a snap step on after each one
    if ((playing || engine.isStepEdit()) && ui::showingOrShot (*this))
    {
        const auto& song = engine.getSong();
        // (between two audio blocks it moves on at the song's tempo: smooth at 144 Hz, round 174e)
        tick = transportedit::patternPlayhead (song, song.currentPattern, transport.positionTicks.load() + engine.playheadAdvanceTicks(),
                                               engine.patternLinearOrigin(), engine.patternPassTicks());
        // round 190im (R13, DL-74): docked in the Clip View for a clip of the grid, the clip's own position while it is
        // launched (Live's manual 8.7) wins over the Playlist's
        if (launchedPlayhead != nullptr)
            if (const auto launched = launchedPlayhead(); launched >= 0.0)
                tick = launched;
    }

    // whenever it moved: the line is anti-aliased, so even a fraction of a pixel shows (zoomed out, a playhead crossing
    // a few pixels a second glides at the display's rate instead of stepping, as FL's does)
    const auto moved = (tick < 0.0) != (playheadTick < 0.0) || std::abs ((tick - playheadTick) * pixelsPerTick) >= 0.002;
    // round 190ip: stopped (step edit keeps it), the playhead is painted again; the overlay goes once that is on screen
    if (gpuPlayhead.isShowing() && (! playing || ! isShowing()))
    {
        gpuPlayhead.hide (tick >= 0.0 && isShowing()); // (gone or no longer shown: at once)
        repaint (playheadColumn (playheadTick));
    }
    if (moved)
    {
        // (old and new column as one rectangle when they overlap: each rectangle of a repaint is a paint)
        auto column = [this] (double t) { return playheadColumn (t); };
        auto dirty = [this] (juce::Rectangle<int> r) {
            if (! r.isEmpty())
                repaint (r);
        };

        const auto before = column (playheadTick);
        playheadTick = tick;
        // while playing the GPU moves it (nothing under it is painted); the frame that starts or ends, the columns are
        // painted once
        const auto gpu = ui::stepMark (gpuPlayhead, playing && tick >= 0.0 && isShowing(), playheadMark(), tick >= 0.0);

        // Follow: a page further when the playhead leaves the view (off: the view stays where it is)
        const auto grid = gridArea();
        // (Pattern mode loops the pattern: the view holds still at its end and comes back in one jump at the wrap;
        // a take with Loop record off, and Song mode, go on past it: plain paging)
        const auto& followSong = engine.getSong();
        const auto loops = followSong.mode == PlayMode::pattern && engine.patternLinearOrigin() < 0.0 && followSong.currentPattern >= 0
                           && followSong.currentPattern < (int) followSong.patterns.size();
        const auto loopTicks = loops ? (double) followSong.activePattern().effectiveLength (followSong.meter()) : 0.0;
        const auto newStart = transportedit::followViewStartInLoop (scrollTicks, grid.getWidth() / pixelsPerTick, tick, 20.0 / pixelsPerTick,
                                                                    20.0 / pixelsPerTick, loopTicks);

        if (EditorGlobals::get().followsNow (EditorGlobals::FollowView::pianoRoll) && tick >= 0.0 && newStart != scrollTicks && drag == Drag::none)
        {
            scrollTicks = newStart;
            followSeenScroll = scrollTicks; // (round 190im: not a scroll by hand)
            updateScrollBars();
            repaint();
            if (gpuPlayhead.isShowing())
                gpuPlayhead.show (playheadMark()); // (at its place in the new page)
        }
        else if (gpu.onOverlay && ! gpu.flipped)
        {
            // (the GPU moved it: nothing under it is painted)
        }
        else if (const auto after = column (tick); ! before.isEmpty() && ! after.isEmpty() && std::abs (after.getX() - before.getX()) <= 14)
            dirty (before.getUnion (after));
        else
        {
            dirty (before);
            dirty (after);
        }
    }
    // round 177d: the notes held in a take grow with the playhead (only their rows, from their start)
    if (engine.isLiveRecording() && isShowing())
    {
        juce::Rectangle<int> area;
        for (const auto& n : engine.liveRecording().held)
        {
            const auto x0 = (int) tickToX ((double) n.start) - 2;
            const auto x1 = juce::jmax (x0 + 8, (int) tickToX ((double) (n.start + n.length)) + 8);
            area = area.getUnion (juce::Rectangle<int> (x0, keyToY (n.key), x1 - x0, rowHeight + 1));
        }
        const auto dirty = area.getUnion (liveHeldArea).getIntersection (gridArea());
        liveHeldArea = area;
        if (! dirty.isEmpty())
            repaint (dirty);
    }
    else if (! liveHeldArea.isEmpty())
    {
        repaint (liveHeldArea);
        liveHeldArea = {};
    }
    return playing || moved || feel;
}
// --- round 168g: FL's Piano roll File / Edit / View items ----------------------------------------------------------------

// Round 190ta (the 0.1.33 REA gap-hunt): FL's Select › Select time around selection (Ctrl+Enter), as the Playlist's (FL
// FUN_00eb1b90 → FUN_00e4ea50): the time selection spans the selected notes, or the view when none is selected; the same
// span again clears it
void PianoRollComponent::selectTimeAroundSelection()
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    auto span = noteedit::spanOf (notes, selection);
    if (span.first < 0)
        span = { (std::int64_t) std::llround (std::max (0.0, scrollTicks)), (std::int64_t) std::llround (std::max (0.0, xToTick (gridArea().getRight()))) };
    if (span.second <= span.first)
        return;
    if (span.first == timeFrom && span.second == timeTo)
        setTimeSelection (-1, -1);
    else
        setTimeSelection (span.first, span.second);
}

// FL's Select previous / next time (Ctrl+Left / Ctrl+Right, FUN_00e43ea0 with Tag -1 / +1): the time selection moves by its
// own length, not before the pattern's start
void PianoRollComponent::moveTimeSelection (int direction)
{
    const auto moved = noteedit::movedTimeSelection (timeFrom, timeTo, direction);
    if (moved.first >= 0)
        setTimeSelection (moved.first, moved.second);
}

void PianoRollComponent::drawTimeRange (std::int64_t from, std::int64_t to, bool startingIn)
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    auto s = selectionBefore;
    // (the notes the range touches, as the Playlist's and FL's: issue #558; the Clip-launch layout: those that start in it)
    if (startingIn)
    {
        for (auto i : channelNotes())
            if (const auto& n = notes[(std::size_t) i]; n.start >= from && n.start < to)
                s.push_back (i);
    }
    else if (to > from)
        for (auto i : noteedit::notesInTime (notes, channelNotes(), from, to))
            s.push_back (i);
    timeFrom = to > from ? from : -1; // (round 168g: the range stays as the time selection)
    timeTo = to > from ? to : -1;     // (both edges on one line: none, as in FL)
    timeFromAll = false;
    playTimeSelection (false);
    setSelection (s);
}

void PianoRollComponent::setTimeSelection (std::int64_t from, std::int64_t to)
{
    if (from < 0 || to <= from)
        from = to = -1;
    timeFromAll = false;
    if (from == timeFrom && to == timeTo)
        return;
    timeFrom = from;
    timeTo = to;
    playTimeSelection (true);
    repaint();
}

// Round 192e (FL, tried live after issue #558; REA_rodada192e.md): in Pattern mode the time selection is what plays, in a
// loop, in every channel. It counts while it is being drawn; once it stands (`settled`), a position outside it goes to its
// start, playing or stopped, and Stop comes back there. Song mode takes no notice of it. The Clip-launch layout: as before.
void PianoRollComponent::playTimeSelection (bool settled, bool fromStart)
{
    const auto plays = layoutstyle::current() != layoutstyle::Style::clipLaunch;
    const auto range = plays ? patternrange::Range { timeFrom, timeTo } : patternrange::Range {};
    overview.repaint();
    engine.setPatternRange (range);
    const auto& song = engine.getSong();
    if (! settled || ! range.active() || song.mode != PlayMode::pattern)
        return;
    const auto& transport = engine.getTransport();
    const auto asked = transport.seekRequest.load();
    const auto at = asked >= 0.0 ? asked : transportedit::patternPlayhead (song, song.currentPattern, transport.positionTicks.load(), -1.0, engine.patternPassTicks());
    if (! fromStart && at >= (double) range.from && at < (double) range.to)
        return;
    engine.seek ((double) range.from);
    EditorGlobals::get().markSeek (range.from, false);
}

void PianoRollComponent::spaceOperation (int kind)
{
    // FL needs a time selection for these (FUN_00eb35f0: nothing without one)
    if (timeFrom < 0 || timeTo <= timeFrom)
    {
        ui::postHint ({ tr ("Select a time range on the ruler first (Ctrl+drag)") }, 2000);
        return;
    }
    std::vector<int> channel;
    const auto& notes = currentPattern (engine.getSong()).notes;
    for (int i = 0; i < (int) notes.size(); ++i)
        if (edits (notes[(std::size_t) i]))
            channel.push_back (i);

    const auto from = timeFrom, to = timeTo;
    const auto& song = engine.getSong();
    const auto end = currentPattern (song).effectiveLength (song.meter());
    const auto who = allChannels ? -1 : engine.getSelectedChannel();
    std::vector<int> moved;
    setSelection ({});
    editNotes ([&] (Pattern& p) {
        if (kind == 0 || kind == 1)
            moved = noteedit::insertSpace (p, channel, from, to, kind == 1);
        else if (kind == 2)
            moved = noteedit::deleteSpace (p, channel, from, to);
        else
            noteedit::trimToSelection (p, who, from, to, end);
        noteedit::sortTracking (p, moved);
    });
    if (kind == 3)
        setTimeSelection (-1, -1); // (FL clears the time selection after a trim)
    knownNoteCount = currentPattern (engine.getSong()).notes.size();
    setSelection (moved); // FL selects the notes that moved (FUN_00e3b1a0)
}

void PianoRollComponent::insertControllerValue()
{
    // FL's Ctrl+I (EEInitAction → FUN_00eb38d0): the event lane's control, its current value, at the start of the
    // time selection (or at the pattern's start)
    const auto target = eventLaneTarget();
    if (! target)
    {
        ui::postHint ({ tr ("Show a control's events in the bottom lane first (its box on the left)") }, 2000);
        return;
    }
    const auto value = engine.getSong().targetValue (*target);
    const auto at = timeFrom >= 0 ? timeFrom : (std::int64_t) 0;
    engine.editSong ([&] (Song& s) { eventedit::setEvent (eventedit::laneFor (currentPattern (s), *target), at, value); });
    repaint (velocityArea());
}

void PianoRollComponent::deleteAllNotes()
{
    // FL's Edit › Delete all (FUN_00e3d230): every note of the edited channel in the pattern, one undo step
    std::vector<int> doomed;
    const auto& notes = currentPattern (engine.getSong()).notes;
    for (int i = 0; i < (int) notes.size(); ++i)
        if (edits (notes[(std::size_t) i]))
            doomed.push_back (i);
    if (doomed.empty())
        return;
    setSelection ({});
    editNotes ([&doomed] (Pattern& p) { noteedit::remove (p, doomed); });
}

bool PianoRollComponent::openScore (const juce::File& file)
{
    juce::MemoryBlock bytes;
    if (! file.loadFileAsData (bytes))
        return false;
    const auto score = prtools::parseScore (std::span<const std::uint8_t> (static_cast<const std::uint8_t*> (bytes.getData()), bytes.getSize()));
    if (! score)
        return false;
    const auto channel = engine.getSelectedChannel();
    if (channel < 0 || channel >= (int) engine.getSong().channels.size())
        return false;
    // FL's score loading (FUN_00ff85c0): the channel's notes in the pattern are replaced by the score's
    const auto loaded = prtools::notesFromScore (*score, channel);
    std::vector<int> added;
    setSelection ({});
    editNotes ([&] (Pattern& p) {
        std::vector<int> old;
        for (int i = 0; i < (int) p.notes.size(); ++i)
            if (p.notes[(std::size_t) i].channel == channel)
                old.push_back (i);
        noteedit::remove (p, old);
        added = noteedit::paste (p, loaded, 0, channel);
        noteedit::sortTracking (p, added);
    });
    knownNoteCount = currentPattern (engine.getSong()).notes.size();
    repaint();
    return true;
}

bool PianoRollComponent::saveScore (const juce::File& file) const
{
    // FL (FUN_0121b1b0): every note of the edited channel; "*.mid" in the same window saves a MIDI file
    const auto& notes = currentPattern (engine.getSong()).notes;
    std::vector<Note> mine;
    for (const auto& n : notes)
        if (n.channel == engine.getSelectedChannel())
            mine.push_back (n);
    if (mine.empty())
        return false;
    if (file.hasFileExtension ("mid;midi"))
    {
        const auto& song = engine.getSong();
        const auto c = engine.getSelectedChannel();
        const auto smf = MidiFileIo::writeNotes (song, mine, c >= 0 && c < (int) song.channels.size() ? song.channels[(std::size_t) c].name : std::string());
        return safewrite::replaceWithData (file, smf.getData(), smf.getSize());
    }
    const auto bytes = prtools::writeScore (mine);
    return safewrite::replaceWithData (file, bytes.data(), bytes.size());
}

void PianoRollComponent::setNoteClipboard (std::vector<Note> notes)
{
    clipboard = std::move (notes);
    publishNotes();
}

bool PianoRollComponent::copyToMidiClipboard() const
{
    const auto& song = engine.getSong();
    const auto c = engine.getSelectedChannel();
    std::vector<Note> mine;
    for (const auto& n : currentPattern (song).notes)
        if (n.channel == c)
            mine.push_back (n);
    if (mine.empty())
        return false;
    const auto smf = MidiFileIo::writeNotes (song, mine, c >= 0 && c < (int) song.channels.size() ? song.channels[(std::size_t) c].name : std::string());
    const auto ok = midiclipboard::put (smf);
    ui::postHint ({ ok ? tr ("Copied {0} notes to the MIDI clipboard", { juce::String ((int) mine.size()) }) : tr ("The clipboard is busy: try again") }, 2000);
    return ok;
}

void PianoRollComponent::pasteFromMidiClipboard()
{
    const auto smf = midiclipboard::get();
    if (! smf)
    {
        ui::postHint ({ tr ("There is no MIDI data in the clipboard") }, 2000);
        return;
    }
    juce::String error;
    const auto midi = MidiFileIo::parseBytes (smf->getData(), smf->getSize(), error);
    if (! midi)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "MIDI", tr ("Could not read the MIDI data in the clipboard. Copy the notes again, then paste."));
        return;
    }
    importMidi (*midi, tr ("MIDI from clipboard")); // (FL: the same "Import MIDI data" window, FUN_00e1d090)
}

bool PianoRollComponent::loadFile (const juce::File& file)
{
    if (isScoreFile (file))
        return openScore (file);
    if (isMidiFile (file))
    {
        juce::String error;
        const auto midi = MidiFileIo::parseFile (file, error);
        if (! midi)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "MIDI", error);
            return true;
        }
        importMidi (*midi, file.getFileName());
        return true;
    }
    if (BrowserComponent::isAudioFile (file))
    {
        loadBackgroundWave (file);
        return true;
    }
    return false;
}

bool PianoRollComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (const juce::File file (f); isScoreFile (file) || isMidiFile (file) || BrowserComponent::isAudioFile (file))
            return true;
    return false;
}

void PianoRollComponent::filesDropped (const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
        if (loadFile (juce::File (f)))
            return;
}

bool PianoRollComponent::isInterestedInDragSource (const juce::DragAndDropTarget::SourceDetails& details)
{
    if (! BrowserComponent::isBrowserDrag (details))
        return false;
    const auto file = BrowserComponent::draggedFile (details);
    return isScoreFile (file) || isMidiFile (file) || BrowserComponent::isAudioFile (file);
}

void PianoRollComponent::itemDropped (const juce::DragAndDropTarget::SourceDetails& details)
{
    loadFile (BrowserComponent::draggedFile (details));
}

bool PianoRollComponent::isBackgroundWaveShown() noexcept
{
    return backgroundWaveOn() && backgroundWave() != nullptr;
}

void PianoRollComponent::setBackgroundWaveShown (bool on)
{
    backgroundWaveOn() = on;
    if (on && backgroundWave() == nullptr)
        ui::postHint ({ tr ("Drop an audio file on the Piano roll to see it as the background waveform") }, 2500);
    repaint();
}

void PianoRollComponent::loadBackgroundWave (const juce::File& file)
{
    // peaks (min / max per 256 samples, every channel) read off the message thread
    juce::Component::SafePointer<PianoRollComponent> safe (this);
    juce::Thread::launch ([file, safe] {
        auto wave = std::make_shared<BackgroundWave>();
        wave->file = file;
        juce::AudioFormatManager formats;
        registerAudioFormats (formats);
        if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr && reader->lengthInSamples > 0)
        {
            wave->sampleRate = reader->sampleRate > 0 ? reader->sampleRate : 44100.0;
            wave->samples = juce::jmin<std::int64_t> (reader->lengthInSamples, (std::int64_t) (wave->sampleRate * 60.0 * 30.0)); // (30 min at most)
            const auto channels = (int) juce::jlimit (1u, 8u, reader->numChannels);
            constexpr int chunk = BackgroundWave::perPeak * 256;
            juce::AudioBuffer<float> buffer (channels, chunk);
            for (std::int64_t pos = 0; pos < wave->samples; pos += chunk)
            {
                const auto n = (int) juce::jmin<std::int64_t> (chunk, wave->samples - pos);
                buffer.clear();
                reader->read (&buffer, 0, n, pos, true, channels > 1);
                for (int b = 0; b < n; b += BackgroundWave::perPeak)
                {
                    auto lo = 0.0f, hi = 0.0f;
                    const auto m = juce::jmin (BackgroundWave::perPeak, n - b);
                    for (int c = 0; c < channels; ++c)
                    {
                        const auto range = juce::FloatVectorOperations::findMinAndMax (buffer.getReadPointer (c, b), m);
                        lo = juce::jmin (lo, range.getStart());
                        hi = juce::jmax (hi, range.getEnd());
                    }
                    wave->lo.push_back (lo);
                    wave->hi.push_back (hi);
                }
            }
        }
        juce::MessageManager::callAsync ([safe, wave] {
            if (wave->lo.empty())
            {
                ui::postHint ({ tr ("This audio file could not be read: try another one") }, 2000);
                return;
            }
            backgroundWave() = wave;
            backgroundWaveOn() = true; // FL: loading one turns the view on (FUN_00ead950 (1))
            if (safe != nullptr)
                safe->repaint();
        });
    });
}

void PianoRollComponent::paintBackgroundWave (juce::Graphics& g, juce::Rectangle<int> grid)
{
    const auto wave = backgroundWave();
    if (! backgroundWaveOn() || wave == nullptr || wave->lo.empty())
        return;
    // FL (FUN_00e45a00): from the pattern's start, as long as the audio lasts at the song tempo, across the whole grid
    // height (centred, 90% of the half height)
    const auto& song = engine.getSong();
    const auto ticksPerSecond = juce::jmax (1.0, song.bpm) / 60.0 * ppq;
    const auto ticksPerPeak = BackgroundWave::perPeak / wave->sampleRate * ticksPerSecond;
    const auto centre = (float) grid.getCentreY();
    const auto amplitude = (float) grid.getHeight() * 0.5f * 0.9f;
    const auto x0 = juce::jmax (grid.getX(), (int) std::floor (tickToX (0.0)));
    const auto x1 = juce::jmin (grid.getRight(), (int) std::ceil (tickToX ((double) wave->lo.size() * ticksPerPeak)));
    if (x1 <= x0)
        return;
    juce::RectangleList<float> bars;
    for (int x = x0; x < x1; ++x)
    {
        const auto p0 = (std::int64_t) std::floor (xToTick (x) / ticksPerPeak);
        const auto p1 = juce::jmax (p0 + 1, (std::int64_t) std::floor (xToTick (x + 1) / ticksPerPeak));
        auto lo = 0.0f, hi = 0.0f;
        for (auto p = juce::jmax<std::int64_t> (0, p0); p < juce::jmin<std::int64_t> ((std::int64_t) wave->lo.size(), p1); ++p)
        {
            lo = juce::jmin (lo, wave->lo[(std::size_t) p]);
            hi = juce::jmax (hi, wave->hi[(std::size_t) p]);
        }
        const auto top = centre - juce::jlimit (0.0f, 1.0f, hi) * amplitude, bottom = centre - juce::jlimit (-1.0f, 0.0f, lo) * amplitude;
        bars.addWithoutMerging ({ (float) x, top, 1.0f, juce::jmax (1.0f, bottom - top) });
    }
    g.setColour (theme::colour::textPrimary.withAlpha (0.16f));
    g.fillRectList (bars);
}

juce::PopupMenu PianoRollComponent::fileMenu()
{
    // FL's EEFileMenu (DFM): Open score, Browse scores, Save score as | Import / Export MIDI, Paste from / Copy to MIDI
    // clipboard
    juce::PopupMenu menu;
    menu.addItem (theme::mnemonic (tr ("Open score..."), 'O') + keyText ("pianoRoll.openScore"), [this] { runAction ("pianoRoll.openScore"); });
    menu.addItem (theme::mnemonic (tr ("Browse scores"), 'B') + keyText ("pianoRoll.browseScores"), onBrowseScores != nullptr, false, [this] { runAction ("pianoRoll.browseScores"); });
    menu.addItem (theme::mnemonic (tr ("Save score as..."), 'S') + keyText ("pianoRoll.saveScore"), [this] { runAction ("pianoRoll.saveScore"); });
    menu.addSeparator();
    menu.addItem (theme::mnemonic (tr ("Import MIDI file..."), 'I') + keyText ("pianoRoll.importMidi"), [this] { runAction ("pianoRoll.importMidi"); });
    menu.addItem (theme::mnemonic (tr ("Export as MIDI file..."), 'E') + keyText ("pianoRoll.exportMidi"), [this] { runAction ("pianoRoll.exportMidi"); });
    menu.addItem (theme::mnemonic (tr ("Paste from MIDI clipboard..."), 'P') + keyText ("pianoRoll.pasteMidiClipboard"), midiclipboard::hasMidi(), false,
                  [this] { runAction ("pianoRoll.pasteMidiClipboard"); });
    menu.addItem (theme::mnemonic (tr ("Copy to MIDI clipboard"), 'C') + keyText ("pianoRoll.copyMidiClipboard"), [this] { runAction ("pianoRoll.copyMidiClipboard"); });
    return menu;
}

juce::PopupMenu PianoRollComponent::editMenu()
{
    // FL's EEEditMenu, the items that apply to notes (DFM; Shift / Transpose = the arrow keys, round 167j)
    const auto hasTime = timeFrom >= 0 && timeTo > timeFrom;
    const auto grid = gridTicks();
    juce::PopupMenu menu;
    // round 190yw (J-undo; LYNX extra "pianoRoll.undoItems", core/InputExtras.h): the app's Undo on top, so the Piano
    // roll's own menu reaches it too. FL 2026's EE Edit menu (FLEngine DFM EEEditMenu: Cut, Copy, Paste, Duplicate, ...)
    // has none; FL's Undo is the main Edit menu's (ShortcutsModule EditUndoAction "Undo" Ctrl+Z, EditUndoBackwardsAction
    // "Undo backwards" Ctrl+Alt+Z): the same items and words here, Live's Undo / Redo in the Clip-launch and Simple
    // layouts (as the main Edit menu). The extra off (and in FL-exact): FL's menu, without them
    if (runAppAction != nullptr && inputextras::pianoRollUndo)
    {
        const auto flStyle = layoutstyle::current() == layoutstyle::Style::pattern;
        menu.addItem (tr ("Undo") + keyText ("edit.undo"), engine.canUndo() || (flStyle && engine.canRedo()), false,
                      [this] { runAppAction ("edit.undo"); });
        if (flStyle)
            menu.addItem (tr ("Undo backwards") + keyText ("edit.undoBackwards"), engine.canUndo(), false, [this] { runAppAction ("edit.undoBackwards"); });
        else
            menu.addItem (tr ("Redo") + keyText ("edit.redo"), engine.canRedo(), false, [this] { runAppAction ("edit.redo"); });
        menu.addSeparator();
    }
    menu.addItem (theme::mnemonic (tr ("Cut"), 't') + keyText ("pianoRoll.cut"), ! selection.empty(), false, [this] { copySelection(); deleteSelection(); });
    menu.addItem (theme::mnemonic (tr ("Copy"), 'C') + keyText ("pianoRoll.copy"), [this] { copySelection(); });
    menu.addItem (tr ("Copy ghost notes"), ! visibleGhostNotes().empty(), false, [this] { copyGhostNotes(); }); // (LYNX, round 177d)
    menu.addItem (theme::mnemonic (tr ("Paste"), 'P') + keyText ("pianoRoll.paste"), ! clipboard.empty() || windowclip::hasIncoming (crossclipboard::Kind::notes), false,
                  [this] { paste(); });
    menu.addItem (theme::mnemonic (tr ("Duplicate"), 'u') + keyText ("pianoRoll.duplicate"), [this] { duplicateSelection(); });
    menu.addItem (theme::mnemonic (tr ("Delete"), 'D') + keyText ("pianoRoll.delete"), ! selection.empty(), false, [this] { deleteSelection(); });
    menu.addItem (theme::mnemonic (tr ("Delete all"), 'a') + keyText ("pianoRoll.deleteAll"), [this] { runAction ("pianoRoll.deleteAll"); });
    menu.addSeparator();
    menu.addItem (tr ("Shift left") + keyText ("pianoRoll.shiftLeft"), ! selection.empty(), false, [this, grid] { nudge (-grid, 0); });
    menu.addItem (tr ("Shift right") + keyText ("pianoRoll.shiftRight"), ! selection.empty(), false, [this, grid] { nudge (grid, 0); });
    menu.addItem (tr ("Transpose up") + keyText ("pianoRoll.transposeUp"), ! selection.empty(), false, [this] { nudge (0, 1); });
    menu.addItem (tr ("Transpose down") + keyText ("pianoRoll.transposeDown"), ! selection.empty(), false, [this] { nudge (0, -1); });
    menu.addItem (tr ("Transpose one octave up") + keyText ("pianoRoll.octaveUp"), ! selection.empty(), false, [this] { nudge (0, 12); });
    menu.addItem (tr ("Transpose one octave down") + keyText ("pianoRoll.octaveDown"), ! selection.empty(), false, [this] { nudge (0, -12); });
    // FL 2026's next item (live check round 190tc, raw/d7c): the selection, all notes when none is selected
    menu.addItem (tr ("Discard lengths") + keyText ("pianoRoll.discardLengths"), ! channelNotes().empty(), false, [this] { discardLengths(); });
    menu.addSeparator();
    menu.addItem (tr ("Insert space") + keyText ("pianoRoll.insertSpace"), hasTime, false, [this] { runAction ("pianoRoll.insertSpace"); });
    menu.addItem (tr ("Slice & insert space") + keyText ("pianoRoll.sliceInsertSpace"), hasTime, false, [this] { runAction ("pianoRoll.sliceInsertSpace"); });
    menu.addItem (tr ("Delete space") + keyText ("pianoRoll.deleteSpace"), hasTime, false, [this] { runAction ("pianoRoll.deleteSpace"); });
    menu.addItem (tr ("Trim") + keyText ("pianoRoll.trimSpace"), hasTime, false, [this] { runAction ("pianoRoll.trimSpace"); });
    menu.addSeparator();
    menu.addItem (tr ("Insert current controller value") + keyText ("pianoRoll.insertControllerValue"), eventLaneTarget().has_value(), false,
                  [this] { runAction ("pianoRoll.insertControllerValue"); });
    return menu;
}

void PianoRollComponent::stampUsed()
{
    if (stampOnlyOne && chordBox.getSelectedId() > 1)
        chordBox.setSelectedId (1, juce::sendNotificationSync);
}

juce::PopupMenu PianoRollComponent::stampMenu()
{
    // the toolbar chord box's items, the chosen one ticked ("Note" = no stamp: single notes); round 190zp-c: FL's first
    // item "Only one" (EEChordTempMenu) above them
    juce::PopupMenu menu;
    menu.addItem (tr ("Only one"), true, stampOnlyOne, [this] { stampOnlyOne = ! stampOnlyOne; });
    menu.addSeparator();
    for (int i = 0; i < chordBox.getNumItems(); ++i)
    {
        const auto id = chordBox.getItemId (i);
        if (id == degreeStampId) // round 190nu: the Scale degree chord, its options beside it
        {
            menu.addItem (chordBox.getItemText (i), true, isDegreeStamp(), [this] { setDegreeStamp (true); });
            menu.addSubMenu (tr ("Scale degree chord options"), degreeOptionsMenu());
            menu.addSeparator();
            continue;
        }
        menu.addItem (chordBox.getItemText (i) + (id == 1 ? keyText ("pianoRoll.stampNone") : juce::String()), true, chordBox.getSelectedId() == id,
                      [this, id] { chordBox.setSelectedId (id, juce::sendNotificationSync); });
    }
    return menu;
}

// Round 190vt (QW-F15): FL's Key labels submenu (EEKbModeMenu; its Presets left out): None / All notes / Root notes /
// Highlighted notes as radio items (Highlighted greyed without scale highlighting), then the "White notes only" check
// (greyed in Root notes). Saved with the settings (onNoteNamesChanged).
juce::PopupMenu PianoRollComponent::keyLabelsMenu()
{
    using K = notenames::KeyLabels;
    juce::PopupMenu menu;
    const auto mode = notenames::keyLabelMode();
    const auto changed = [safe = juce::Component::SafePointer<PianoRollComponent> (this)] {
        if (safe == nullptr)
            return;
        if (safe->onNoteNamesChanged != nullptr)
            safe->onNoteNamesChanged();
        safe->repaint();
    };
    const auto radio = [&menu, mode, changed] (const juce::String& text, K value, bool enabled) {
        menu.addItem (juce::PopupMenu::Item (text).setEnabled (enabled).setTicked (mode == value).setAction ([value, changed] {
            notenames::keyLabels.store ((int) value);
            changed();
        }));
    };
    const auto scaleShown = isAutoScale() ? autoKey >= 0 : scaleIndex() > 0;
    radio (tr ("None"), K::none, true);
    radio (tr ("All notes"), K::all, true);
    radio (tr ("Root notes"), K::root, true);
    radio (tr ("Highlighted notes"), K::highlighted, scaleShown || mode == K::highlighted);
    menu.addSeparator();
    menu.addItem (tr ("White notes only"), mode != K::root, notenames::whiteKeysOnly.load(), [changed] {
        notenames::whiteKeysOnly.store (! notenames::whiteKeysOnly.load());
        changed();
    });
    return menu;
}

juce::PopupMenu PianoRollComponent::viewMenu()
{
    // FL's EEViewMenu, its "Helpers" items (DFM)
    juce::PopupMenu menu;
    {
        // round 190zx: FL's View › Grid section (FL 2026 capture raw/fl-pr-viewmenu.png): Grid contrast, Invert grid, Time segments
        auto safe = juce::Component::SafePointer<PianoRollComponent> (this);
        const auto changed = [safe] {
            if (safe != nullptr)
                safe->repaint();
            if (EditorGlobals::get().onOptionsChanged) // (saved with the ui settings)
                EditorGlobals::get().onOptionsChanged();
        };
        menu.addSectionHeader (tr ("Grid"));
        juce::PopupMenu contrast;
        const char* contrastNames[] { TR_NOOP ("Low"), TR_NOOP ("Medium"), TR_NOOP ("High") };
        for (int i = 0; i < 3; ++i)
            contrast.addItem (tr (contrastNames[i]), true, gridContrast == i, [i, changed] { gridContrast = i; changed(); });
        menu.addSubMenu (tr ("Grid contrast"), contrast);
        menu.addItem (tr ("Invert grid"), true, invertGrid, [changed] { invertGrid = ! invertGrid; changed(); });
        juce::PopupMenu segments;
        const char* segmentNames[] { TR_NOOP ("None"), TR_NOOP ("Beats"), TR_NOOP ("Bars"), TR_NOOP ("4 bars"), TR_NOOP ("Markers") };
        for (int i = 0; i < 5; ++i)
            segments.addItem (tr (segmentNames[i]), true, timeSegments == i, [i, changed] { timeSegments = i; changed(); });
        menu.addSubMenu (tr ("Time segments"), segments);
        menu.addSectionHeader (tr ("Helpers"));
    }
    menu.addItem (tr ("Note grid highlights") + keyText ("pianoRoll.gridHighlights"), true, gridHighlights, [this] { runAction ("pianoRoll.gridHighlights"); });
    menu.addSubMenu (tr ("Scale highlighting"), scaleHighlightMenu()); // (round 190jv; FL's EEAutoKeyMenu)
    menu.addItem (tr ("Show chord name for selection") + keyText ("pianoRoll.showChordName"), true, showChordName,
                  [this] { runAction ("pianoRoll.showChordName"); });
    menu.addItem (tr ("Shift selects with the Draw tool too, and only adds (LYNX)") + keyText ("pianoRoll.shiftSelectsInDraw"), true,
                  shiftSelectsInDraw, [this] { runAction ("pianoRoll.shiftSelectsInDraw"); }); // (PR #384; a LYNX extra, round 190up)
    menu.addItem (tr ("Background waveform") + keyText ("pianoRoll.backgroundWave"), true, isBackgroundWaveShown(),
                  [this] { runAction ("pianoRoll.backgroundWave"); });
    menu.addItem (tr ("Ruler: song bars (LYNX)") + keyText ("pianoRoll.songBarsRuler"), true, songBarsRuler, [this] { runAction ("pianoRoll.songBarsRuler"); });
    // round 190pf (research190oe P13): the rows light the Chord lane's chord at the song position
    menu.addItem (tr ("Highlight the Chord lane's chord (LYNX)"), true, chordlane::pianoRollHighlight(), [this] {
        workflowextras::setExtra ("pianoRoll.chordHighlight", ! chordlane::pianoRollHighlight());
        repaint();
    });
    if (layoutstyle::current() != layoutstyle::Style::clipLaunch) // (round 190on: the Clip-launch layout always offers them)
        menu.addItem (tr ("Stacked controller lanes (LYNX)") + keyText ("pianoRoll.stackedLanes"), true, stackedLanesExtra,
                      [this] { runAction ("pianoRoll.stackedLanes"); });
    {
        // round 190j (discussion #136): flat = LYNX's keyboard until round 190oo; "Piano keys" = FL 2026's own keyboard
        // (the white keys meet behind the black ones, with lines only between B / C and E / F: flshots/fl-pr-keys-x3.png),
        // the default since round 190oo (O-2); the lined piano keys stay as they were
        juce::PopupMenu style;
        const auto add = [this, &style] (const juce::String& name, pianokeys::Style value) {
            style.addItem (name, true, keyStyle == value, [this, value] { setKeyStyle (value); });
        };
        add (tr ("Flat keys"), pianokeys::Style::flat);
        add (tr ("Piano keys"), pianokeys::Style::fl);
        add (tr ("Piano keys (lines between the white keys)"), pianokeys::Style::piano);
        menu.addSubMenu (tr ("Keyboard style"), style);
    }
    menu.addSubMenu (tr ("Key labels"), keyLabelsMenu()); // round 190vt (QW-F15): FL's View › Keyboard options › Key labels
    if (const auto wave = backgroundWave())
        menu.addItem (tr ("Remove the background waveform ({0})", { wave->file.getFileName() }), [this] {
            backgroundWave().reset();
            backgroundWaveOn() = false;
            repaint();
        });
    return menu;
}

// FL's View › Scale highlighting (EEAutoKeyMenu, round 190jv): in FL's DFM order — "Root note" and the twelve roots,
// "Scale", Snap to scale, FL's Default / Black notes (LYNX: "No scale", the black-key rows) and Automatic; FL appends
// its Reference scales after the last of them, here LYNX's scale list (the toolbar scale box's). The roots apply to a
// chosen scale, so they wait for one.
juce::PopupMenu PianoRollComponent::scaleHighlightMenu()
{
    juce::PopupMenu menu;
    const auto scale = scaleIndex(), root = scaleRoot();
    menu.addSectionHeader (tr ("Root note"));
    for (int r = 0; r < 12; ++r)
        menu.addItem (juce::String (notenames::pitchName (r)), scale > 0, scale > 0 && root == r, [this, r] { setScale (r, scaleIndex()); });
    // issue #203 (round 190ll): FL draws the roots and the scales in two columns ("Root note" | "Scale"; live190cq
    // curves190bw-05c-scale-highlighting-menu.png), the toolbar's scale box opens this menu too
    menu.addColumnBreak();
    menu.addSectionHeader (tr ("Scale"));
    menu.addItem (tr ("Snap notes to the scale") + keyText ("pianoRoll.scaleSnap"), scale > 0, scaleSnap, [this] { setScaleSnap (! scaleSnap); });
    // FL's radio group Default / Black notes / Automatic (round 190mq, issue #212: Default = no black-key rows)
    menu.addItem (tr ("Default"), true, scaleBox.getSelectedId() == 1 && ! blackKeyRows, [this] {
        blackKeyRows = false;
        setScale (0, 0);
        repaint();
    });
    menu.addItem (tr (notetools::scales()[0].name), true, scaleBox.getSelectedId() == 1 && blackKeyRows, [this] {
        blackKeyRows = true;
        setScale (0, 0);
        repaint();
    });
    menu.addItem (tr ("Automatic"), true, isAutoScale(), [this] { setAutoScale (true); });
    menu.addSeparator();
    for (int s = 1; s < (int) notetools::scales().size(); ++s)
        menu.addItem (tr (notetools::scales()[(std::size_t) s].name), true, scale == s, [this, s, root] { setScale (root, s); });
    return menu;
}

// --- round 190nu: the Scale degree chord's ghost and its preview (core/KeyRegions.h) -----------------------------------
juce::Rectangle<int> PianoRollComponent::degreeGhostArea() const
{
    if (degreeGhost.tick < 0 || degreeGhost.keys.empty())
        return {};
    const auto lo = *std::min_element (degreeGhost.keys.begin(), degreeGhost.keys.end());
    const auto hi = *std::max_element (degreeGhost.keys.begin(), degreeGhost.keys.end());
    const auto x = (int) tickToX ((double) degreeGhost.tick);
    const auto w = juce::jmax (6, (int) ((double) degreeGhost.length * pixelsPerTick)) + 200; // (and its label)
    return juce::Rectangle<int>::leftTopRightBottom (x - 2, keyToY (hi) - 22, x + w, keyToY (lo) + rowHeight + 22).getIntersection (gridArea());
}

void PianoRollComponent::clearDegreeGhost()
{
    stopDegreeHear();
    if (degreeGhost.tick < 0)
        return;
    repaint (degreeGhostArea());
    degreeGhost = {};
}

void PianoRollComponent::updateDegreeGhost (juce::Point<int> at)
{
    const auto tool = tools.getTool();
    bool right = false;
    if (! isDegreeStamp() || drag != Drag::none || ! gridArea().contains (at) || (tool != EditTool::pencil && tool != EditTool::brush)
        || noteAt (at.x, at.y, right) >= 0)
        return clearDegreeGhost();
    DegreeGhost next;
    next.tick = juce::jmax<std::int64_t> (0, snap (xToTick (at.x), true));
    next.length = newNoteLength();
    const auto clicked = yToKey (at.y);
    next.keys = stampKeys (clicked, next.tick);
    const auto scale = scaleDegreesAt (next.tick);
    if (! scale.valid())
        next.label = tr ("No key here: add a key marker (Time markers) or choose a scale");
    else
    {
        int root = clicked;
        const auto shape = keyregions::diatonicChord (scale, clicked, degreeSize, degreeInversion, root);
        std::vector<int> keys;
        for (const auto i : shape)
            keys.push_back (root + i);
        const auto numeral = keyregions::degreeNumeral (scale, root, keys, degreeSize);
        const auto detected = prtools::detectChord (keys, notenames::currentFlats.load() || keyregions::prefersFlats (scale));
        next.label = lynx::utf8text::toJuce (numeral) + (detected ? juce::String::fromUTF8 ("  \xc2\xb7  ") + lynx::utf8text::toJuce (detected->name) : juce::String());
    }
    if (next.tick == degreeGhost.tick && next.keys == degreeGhost.keys && next.label == degreeGhost.label)
        return;
    repaint (degreeGhostArea());
    degreeGhost = std::move (next);
    repaint (degreeGhostArea());
    // the preview: the chord sounds once the mouse rests on it (a quarter of a second), not while it moves on
    stopDegreeHear();
    if (degreeHear && scale.valid())
    {
        degreeHearStage = 0;
        degreeHearTimer.startTimer (300);
    }
}

void PianoRollComponent::degreeHearStep()
{
    for (const auto k : degreeSounding)
        engine.sendLiveNote (degreeSoundingChannel, k, 0.0f, false);
    degreeSounding.clear();
    if (degreeHearStage == 0 && degreeGhost.tick >= 0)
    {
        degreeSoundingChannel = engine.getSelectedChannel();
        for (const auto k : degreeGhost.keys)
        {
            engine.sendLiveNote (degreeSoundingChannel, k, noteTemplate.velocity, true);
            degreeSounding.push_back (k);
        }
        degreeHearStage = 1;
        degreeHearTimer.startTimer (700); // (how long it sounds)
        return;
    }
    degreeHearTimer.stopTimer();
}

void PianoRollComponent::stopDegreeHear()
{
    degreeHearTimer.stopTimer();
    for (const auto k : degreeSounding)
        engine.sendLiveNote (degreeSoundingChannel, k, 0.0f, false);
    degreeSounding.clear();
    degreeHearStage = 0;
}

juce::PopupMenu PianoRollComponent::degreeOptionsMenu()
{
    juce::PopupMenu menu;
    const auto pick = [this] (keyregions::DegreeSize size) {
        degreeSize = size;
        degreeGhost.label.clear(); // (the ghost takes the new shape at the next mouse move)
        if (mixeroptions::changed) mixeroptions::changed();   // (saved with the UI options)
    };
    menu.addSectionHeader (tr ("Chord"));
    menu.addItem (tr ("Triad"), true, degreeSize == keyregions::DegreeSize::triad, [pick] { pick (keyregions::DegreeSize::triad); });
    menu.addItem (tr ("6th"), true, degreeSize == keyregions::DegreeSize::sixth, [pick] { pick (keyregions::DegreeSize::sixth); });
    menu.addItem (tr ("7th"), true, degreeSize == keyregions::DegreeSize::seventh, [pick] { pick (keyregions::DegreeSize::seventh); });
    menu.addItem (tr ("9th"), true, degreeSize == keyregions::DegreeSize::ninth, [pick] { pick (keyregions::DegreeSize::ninth); });
    menu.addSectionHeader (tr ("Inversion"));
    const char* names[] = { TR_NOOP ("Root position"), TR_NOOP ("1st inversion"), TR_NOOP ("2nd inversion"), TR_NOOP ("3rd inversion"), TR_NOOP ("4th inversion") };
    const auto most = degreeSize == keyregions::DegreeSize::triad ? 2 : degreeSize == keyregions::DegreeSize::ninth ? 4 : 3;
    for (int i = 0; i <= most; ++i)
        menu.addItem (tr (names[i]), true, degreeInversion == i, [this, i] {
            degreeInversion = i;
            if (mixeroptions::changed) mixeroptions::changed();
        });
    menu.addSeparator();
    menu.addItem (tr ("Hear the chord before clicking"), true, degreeHear, [this] {
        degreeHear = ! degreeHear;
        if (! degreeHear)
            stopDegreeHear();
        if (mixeroptions::changed) mixeroptions::changed();
    });
    return menu;
}

// FL's key menu (View › Scale highlighting's, on a key marker: "Root note" and "Scale" side by side; Default and Black
// notes first): a root keeps the scale, a scale keeps the root; for a new marker the root shown is the key in force there
juce::PopupMenu PianoRollComponent::keyChoiceMenu (const keyregions::State& current, std::function<void (keyregions::State)> pick)
{
    return keyChoiceMenu (current, scaleTonic(), std::move (pick));
}

juce::PopupMenu PianoRollComponent::keyChoiceMenu (const keyregions::State& current, int tonic, std::function<void (keyregions::State)> pick)
{
    juce::PopupMenu menu;
    const auto isKey = current.kind == keyregions::State::key;
    const auto root = isKey ? current.value.root : juce::jmax (0, tonic);
    const auto scale = isKey ? current.value.flScale : keyregions::majorScale();
    menu.addSectionHeader (tr ("Root note"));
    for (int r = 0; r < 12; ++r)
        menu.addItem (juce::String (notenames::pitchName (r)), true, isKey && root == r,
                      [pick, r, scale] { pick ({ keyregions::State::key, { r, scale } }); });
    menu.addColumnBreak();
    menu.addSectionHeader (tr ("Scale"));
    menu.addItem (tr ("Default"), true, current.kind == keyregions::State::editor, [pick] { pick ({ keyregions::State::editor, {} }); });
    menu.addItem (tr ("Black notes"), true, current.kind == keyregions::State::none, [pick] { pick ({ keyregions::State::none, {} }); });
    menu.addSeparator();
    const auto& list = notetools::flReferenceScales();
    for (int k = 0; k < (int) list.size(); ++k) // (in FL's menu order: rollup 0.1.31 step 3)
    {
        const auto i = notetools::flMenuScaleIndex (k);
        menu.addItem (tr (list[(std::size_t) i].name), true, isKey && scale == i, [pick, root, i] { pick ({ keyregions::State::key, { root, i } }); });
    }
    return menu;
}

// --- the pattern's time markers (round 168g, docs/analise/REA_rodada168g.md §M13) --------------------------------------
juce::PopupMenu PianoRollComponent::markersMenu()
{
    // FL's EEMarkerMenu (the Piano roll shows the Playlist's Time markers items, on the pattern's own markers)
    juce::PopupMenu menu;
    menu.addItem (tr ("Add one...") + keyText ("pianoRoll.markerAdd"), [this] { runAction ("pianoRoll.markerAdd"); });
    menu.addItem (tr ("Add auto") + keyText ("pianoRoll.markerAuto"), [this] { runAction ("pianoRoll.markerAuto"); });
    {
        // round 190ta: FL's "Add two..." (EEMarkerAddTwoMenu, between Add auto and Add one every; live check 11-30): greyed
        // without a time selection; FL's "Marker base name" prompt, then "<name> - start" / "<name> - end" at its two ends
        const auto from = timeFrom, to = timeTo;
        menu.addItem (tr ("Add two..."), from >= 0 && to > from, false, [this, from, to] { askMarkerPair (from, to); });
    }
    {
        // round 190ta: FL's "Add one every" › Bar / 2 / 4 / 8 bars (EEMarkerAddEvery*Menu, after Add auto as in FL's EEMenu):
        // the time selection, else the whole pattern
        juce::PopupMenu every;
        for (auto [bars, text] : { std::pair { 1, TR_NOOP ("Bar") }, { 2, TR_NOOP ("2 bars") }, { 4, TR_NOOP ("4 bars") }, { 8, TR_NOOP ("8 bars") } })
            every.addItem (tr (text), [this, bars = bars] {
                const auto from = timeFrom, to = timeTo;
                engine.editSong ([bars, from, to] (Song& s) {
                    auto& p = currentPattern (s);
                    noteedit::addPatternMarkersEvery (p, bars, from, to, p.effectiveLength (s.meter()), s.meter());
                });
                repaint();
            });
        menu.addSubMenu (tr ("Add one every"), every);
    }
    menu.addItem (tr ("Add time signature change...") + keyText ("pianoRoll.markerSignature"), [this] { runAction ("pianoRoll.markerSignature"); });
    {
        // round 190nu: FL's "Add key marker" (at the time selection's start, else the playhead, as the other markers here)
        // and LYNX's key region over the time selection (its end brings back what was there)
        const auto tick = markerKeyTick();
        const auto here = keyregions::stateAt (currentPattern (engine.getSong()), tick);
        menu.addSubMenu (tr ("Add key marker"), keyChoiceMenu (here, [this, tick] (keyregions::State s) { addKeyMarker (tick, s); }));
    }
    const auto any = ! currentPattern (engine.getSong()).markers.empty();
    // round 190ta: FL's Time markers › "Delete" (EEMarkerDelAllMenu, FL's last item, after Add key marker): the markers in the
    // time selection, else every marker (the Playlist's item since #281); enabled with no marker too, as FL's (live 11-30)
    menu.addItem (tr ("Delete"), [this] {
        const auto from = timeFrom, to = timeTo;
        engine.editSong ([from, to] (Song& s) { noteedit::deletePatternMarkersIn (currentPattern (s), from, to); });
        repaint();
    });
    // LYNX's own items after FL's (round 190ta, the coordinator's review of pair 04): the key region over the time selection
    // (round 190nu) and Delete all markers
    menu.addSeparator();
    {
        const auto here = keyregions::stateAt (currentPattern (engine.getSong()), markerKeyTick());
        const auto hasTime = timeFrom >= 0 && timeTo > timeFrom;
        const auto from = timeFrom, to = timeTo;
        menu.addSubMenu (tr ("Key region for the time selection"),
                         keyChoiceMenu (hasTime ? keyregions::stateAt (currentPattern (engine.getSong()), from) : here,
                                        [this, from, to] (keyregions::State s) { addKeyRegion (from, to, s); }),
                         hasTime);
    }
    menu.addItem (tr ("Delete all markers"), any, false, [this] {
        engine.editSong ([] (Song& s) { currentPattern (s).markers.clear(); });
        repaint();
    });
    return menu;
}

std::int64_t PianoRollComponent::markerKeyTick() const
{
    // like the Playlist's (FL FUN_0122b0d0 / FUN_01229d20): the time selection's start; else the playhead when it is
    // in view; else the bar line nearest the view's left edge
    // (one from the very start does not count, as for paste: after Ctrl+A the marker goes to the playhead; FL 2026 live, issue #558)
    if (timeFrom > 0 && timeTo > timeFrom)
        return timeFrom;
    const auto left = std::max (0.0, scrollTicks);
    const auto right = xToTick (gridArea().getRight());
    if (playheadTick >= left && playheadTick <= right)
        return (std::int64_t) playheadTick;
    const auto at = (std::int64_t) left;
    const auto bar = metergrid::barAt (currentPattern (engine.getSong()).markers, engine.getSong().meter(), at);
    return at - bar.tick > bar.length / 2 ? bar.tick + bar.length : bar.tick;
}

void PianoRollComponent::askMarkerPair (std::int64_t from, std::int64_t to)
{
    // FL's TNameEditForm "Marker base name", empty at first (round 190ta)
    auto* window = new juce::AlertWindow (tr ("Marker base name"), {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", {});
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PianoRollComponent> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, from, to, window] (int result) {
                                 if (result != 1 || safe == nullptr)
                                     return;
                                 const auto base = window->getTextEditorContents ("name").trim().toStdString();
                                 safe->engine.editSong ([from, to, base] (Song& s) { noteedit::addPatternMarkerPair (currentPattern (s), from, to, base); });
                                 safe->repaint();
                             }),
                             true);
}

void PianoRollComponent::editPatternMarker (std::int64_t tick, int existing)
{
    const auto& markers = currentPattern (engine.getSong()).markers;
    const auto current = existing >= 0 && existing < (int) markers.size() ? lynx::utf8text::toJuce (markers[(std::size_t) existing].name)
                                                                          : tr ("Marker");
    // FL's "Marker name" prompt
    auto* window = new juce::AlertWindow (existing >= 0 ? tr ("Rename marker") : tr ("New marker"), {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", current);
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PianoRollComponent> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, tick, existing, window] (int result) {
                                 if (result != 1 || safe == nullptr)
                                     return;
                                 const auto name = window->getTextEditorContents ("name").trim().toStdString();
                                 safe->engine.editSong ([tick, existing, name] (Song& s) {
                                     auto& p = currentPattern (s);
                                     if (existing < 0)
                                         noteedit::addPatternMarker (p, { tick, name, 0, 4 });
                                     else if (existing < (int) p.markers.size())
                                         p.markers[(std::size_t) existing].name = name;
                                 });
                                 safe->repaint();
                             }),
                             true);
}

namespace
{
// round 190zz (owner, FL 2026 capture polish035_190zx/raw/fl-timesig-x3.png): FL's "Time signature change" window lays its two
// fields out as a form, each label right-aligned BESIDE its box inside an inset panel, and Accept under the panel's right
// edge. JUCE's AlertWindow puts a combo box's label above it, so the boxes are added without labels and this window places
// them, its own two labels and the button after JUCE's layout (which runs again on a look-and-feel change)
class SignatureWindow final : public juce::AlertWindow
{
public:
    SignatureWindow (juce::Component* associated)
        : juce::AlertWindow (tr ("Time signature change"), juce::String(), juce::MessageBoxIconType::NoIcon, associated)
    {
        for (auto* label : { &numeratorLabel, &denominatorLabel })
        {
            label->setJustificationType (juce::Justification::centredRight);
            label->setBorderSize ({}); // (the width below is the text's own: no inset that would cut "Denominator")
            label->setInterceptsMouseClicks (false, false);
            addAndMakeVisible (label);
        }
    }

    void placeFields()
    {
        auto* numerator = getComboBoxComponent ("numerator");
        auto* denominator = getComboBoxComponent ("denominator");
        juce::Button* accept = nullptr;
        for (auto* child : getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (child))
                accept = b;
        if (numerator == nullptr || denominator == nullptr || accept == nullptr)
            return;
        const auto font = getLookAndFeel().getAlertWindowMessageFont();
        for (auto* label : { &numeratorLabel, &denominatorLabel })
            label->setFont (font);
        constexpr int rowH = 24, rowGap = 8, boxW = 64, labelGap = 8, pad = 12;
        const auto labelW = (int) std::ceil (juce::jmax (lynx::textcache::stringWidth (font, numeratorLabel.getText()),
                                                         lynx::textcache::stringWidth (font, denominatorLabel.getText()))) + 4;
        const auto formW = labelW + labelGap + boxW;
        const auto panelW = juce::jmin (getWidth() - 32, formW + 2 * pad + 24);
        const auto top = numerator->getY();
        panel = { (getWidth() - panelW) / 2, top - 4, panelW, 2 * pad + 2 * rowH + rowGap };
        auto rows = panel.reduced (pad);
        const auto formX = panel.getX() + (panel.getWidth() - formW) / 2;
        const auto place = [&] (juce::Label& label, juce::ComboBox& box) {
            const auto row = rows.removeFromTop (rowH);
            label.setBounds (formX, row.getY(), labelW, rowH);
            box.setBounds (formX + labelW + labelGap, row.getY(), boxW, rowH);
            rows.removeFromTop (rowGap);
        };
        place (numeratorLabel, *numerator);
        place (denominatorLabel, *denominator);
        const auto buttonY = panel.getBottom() + 12;
        accept->setTopLeftPosition (panel.getRight() - accept->getWidth(), buttonY);
        setSize (getWidth(), buttonY + accept->getHeight() + 14);
        repaint();
    }

    void lookAndFeelChanged() override
    {
        juce::AlertWindow::lookAndFeelChanged();
        placeFields();
    }

    void paint (juce::Graphics& g) override
    {
        juce::AlertWindow::paint (g);
        if (panel.isEmpty())
            return;
        // FL's inset panel: a shade darker than the window's body, with its edge
        g.setColour (theme::colour::bg1);
        g.fillRoundedRectangle (panel.toFloat(), 3.0f);
        g.setColour (theme::colour::border);
        g.drawRoundedRectangle (panel.toFloat().reduced (0.5f), 3.0f, 1.0f);
    }

private:
    juce::Label numeratorLabel { {}, tr ("Numerator") }, denominatorLabel { {}, tr ("Denominator") };
    juce::Rectangle<int> panel;
};
} // namespace

std::unique_ptr<juce::AlertWindow> PianoRollComponent::makeSignatureWindow (int numerator, int denominator, juce::Component* associated)
{
    auto window = std::make_unique<SignatureWindow> (associated);
    juce::StringArray numerators, denominators;
    for (int n = 1; n <= 32; ++n)
        numerators.add (juce::String (n));
    for (int d : { 1, 2, 4, 8, 16, 32 })
        denominators.add (juce::String (d));
    window->addComboBox ("numerator", numerators, {}); // (round 190zz: the labels sit beside the boxes, SignatureWindow)
    window->addComboBox ("denominator", denominators, {});
    for (const auto* id : { "numerator", "denominator" })
        window->getComboBoxComponent (id)->getProperties().set ("lynxFlCombo", true);
    window->getComboBoxComponent ("numerator")->setText (juce::String (numerator), juce::dontSendNotification);
    window->getComboBoxComponent ("denominator")->setText (juce::String (denominator), juce::dontSendNotification);
    window->addButton (tr ("Accept"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->setEscapeKeyCancels (true);
    window->placeFields();
    return window;
}

void PianoRollComponent::addPatternSignatureByKey()
{
    const auto& song = engine.getSong();
    const auto hasTime = timeFrom >= 0 && timeTo > timeFrom;
    const auto from = hasTime ? timeFrom : snap ((double) markerKeyTick(), true);
    const auto to = hasTime ? timeTo : (std::int64_t) -1;
    const auto current = noteedit::patternSignatureAt (currentPattern (song), from, song.meter());

    // round 190zx (FL 2026 capture raw/fl-timesig-x3.png): FL's "Time signature change" window, Numerator / Denominator
    // in FL's boxes and one Accept button (Esc closes it, as FL's ×)
    auto* window = makeSignatureWindow (current.first, current.second, this).release();
    juce::Component::SafePointer<PianoRollComponent> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, from, to, window] (int result) {
                                 if (result != 1 || safe == nullptr)
                                     return;
                                 const auto n = window->getComboBoxComponent ("numerator")->getText().getIntValue();
                                 const auto d = window->getComboBoxComponent ("denominator")->getText().getIntValue();
                                 safe->engine.editSong ([from, to, n, d] (Song& s) {
                                     noteedit::addPatternSignatureChange (currentPattern (s), from, to, n, d, s.meter());
                                 });
                                 safe->repaint();
                             }),
                             true);
}

int PianoRollComponent::markerAtX (int x) const
{
    // the flag and the name to its right (the last one drawn wins, as it is on top)
    const auto& markers = currentPattern (engine.getSong()).markers;
    for (int i = (int) markers.size() - 1; i >= 0; --i)
    {
        const auto mx = (int) tickToX ((double) markers[(std::size_t) i].tick);
        if (x >= mx - 3 && x <= mx + 60)
            return i;
    }
    return -1;
}

void PianoRollComponent::showPatternMarkerMenu (int index)
{
    patternMarkerMenu (index).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

juce::PopupMenu PianoRollComponent::patternMarkerMenu (int index)
{
    juce::PopupMenu menu;
    const auto& markers = currentPattern (engine.getSong()).markers;
    if (index >= 0 && index < (int) markers.size()) // (FL's heading: "C Minor Natural (Aeolian) - Key/Scale at 3:01:00")
    {
        const auto& m = markers[(std::size_t) index];
        auto title = lynx::utf8text::toJuce (m.name);
        if (m.action != 0)
            title += " - " + tr (markers::actionName (m.action));
        menu.addSectionHeader (title);
    }
    menu.addItem (tr ("Rename marker..."), [this, index] { editPatternMarker (0, index); });
    menu.addItem (tr ("Delete marker"), [this, index] {
        engine.editSong ([index] (Song& s) {
            auto& markers = currentPattern (s).markers;
            if (index >= 0 && index < (int) markers.size())
                markers.erase (markers.begin() + index);
        });
        repaint();
    });
    // round 190nu: FL's Action › Key/scale (on any marker: it becomes a key marker, named after its key)
    if (index >= 0 && index < (int) markers.size())
    {
        const auto& m = markers[(std::size_t) index];
        const auto now = keyregions::isKeyMarker (m) ? keyregions::stateOf (m) : keyregions::stateAt (currentPattern (engine.getSong()), m.tick);
        menu.addSubMenu (tr ("Key/scale"), keyChoiceMenu (now, [this, index] (keyregions::State s) {
                             engine.editSong ([index, s] (Song& song) {
                                 auto& list = currentPattern (song).markers;
                                 if (index >= 0 && index < (int) list.size())
                                     keyregions::setState (list[(std::size_t) index], s);
                             });
                             repaint();
                         }),
                         true, juce::Image(), keyregions::isKeyMarker (m));
        // round 190zp-c (C-patterns 81f060, ledger playlist-0013): FL's EEMarkerMenu › Action › "Pattern length"
        // (EEMarkerMode6Menu, .flp marker type 6): the pattern ends at this marker (its set length, one undo step); the
        // other markers of the pattern lose that action. None makes it a plain marker again (the length stays).
        menu.addSectionHeader (tr ("Action"));
        const auto setAction = [this, index] (int action) {
            engine.editSong ([index, action] (Song& song) {
                auto& pattern = currentPattern (song);
                auto& list = pattern.markers;
                if (index < 0 || index >= (int) list.size())
                    return;
                if (action == Marker::patternLength)
                {
                    for (auto& other : list)
                        if (other.action == Marker::patternLength)
                            other.action = Marker::none;
                    if (const auto tick = list[(std::size_t) index].tick; tick > 0)
                    {
                        pattern.lengthTicks = tick;
                        pattern.draftLength = false;
                    }
                }
                list[(std::size_t) index].action = action;
            });
            repaint();
        };
        quickpick::addRadioItem (menu, tr ("None"), m.action == Marker::none, [setAction] { setAction (Marker::none); });
        quickpick::addRadioItem (menu, tr ("Pattern length"), m.action == Marker::patternLength, [setAction] { setAction (Marker::patternLength); });
    }
    menu.addSeparator();
    menu.addSubMenu (tr ("Time markers"), markersMenu());
    return menu;
}
// --- MPE lanes (round 190hy, issue #108; core/NoteCurves.h, docs/analise/REA_rodada190hy-mpe.md) -------------------
// Each note's own pitch bend / slide / pressure curve, edited as Live 11+ edits its note expression: the lane shows the
// curves over the notes' lengths (the selected notes brighter), a drag draws the curve of the note under the mouse (a
// selected one first), a point is dragged to move it and double-clicked to delete it; LYNX's own lane gestures on top
// (right-drag erases, Alt+click clears). FL 2026 has no per-note curves (FLEngine / Fruity Wrapper strings: none).

void PianoRollComponent::setMpeView (bool on)
{
    if (mpeStacked == on)
        return;
    mpeStacked = on;
    // (three lanes need room: the Clip-launch dock's 30 px lane grows while the MPE tab shows)
    if (fitKeysToNotes && ! on)
        velocityHeight = compactVelocityHeight; // (on: layoutEventPane sizes the three lanes)
    resized();
    repaint();
}

std::vector<std::pair<juce::Rectangle<int>, int>> PianoRollComponent::mpeLaneAreas() const
{
    std::vector<std::pair<juce::Rectangle<int>, int>> out;
    const auto lane = velocityArea();
    if (lane.getHeight() < 12)
        return out;
    if (mpeStacked) // (round 190jd: the lanes the "Show Lane:" menu checks, stacked in its order, over the footer)
    {
        auto rest = lane.withTrimmedBottom (mpetab::footerHeight);
        const auto shown = mpetab::shownLanes (mpeShownLanes);
        const auto h = rest.getHeight() / juce::jmax (1, (int) shown.size());
        for (std::size_t k = 0; k < shown.size(); ++k)
            out.push_back ({ k + 1 < shown.size() ? rest.removeFromTop (h) : rest, mpeLaneIdOf (shown[k]) });
    }
    else if (isMpeLane (laneId()))
        out.push_back ({ lane, laneId() });
    return out;
}

int PianoRollComponent::mpeLaneAt (juce::Point<int> p, juce::Rectangle<int>* area) const
{
    for (const auto& [r, id] : mpeLaneAreas())
        if (r.contains (p))
        {
            if (area != nullptr)
                *area = r;
            return id;
        }
    return 0;
}

float PianoRollComponent::mpePitchRange() const
{
    // ±12 semitones, or ±24 / ±48 when a shown note's curve goes further (Live's lane spans the MPE range, ±48)
    auto reach = 0.0f;
    const auto& notes = currentPattern (engine.getSong()).notes;
    for (auto i : channelNotes())
        if (const auto& n = notes[(std::size_t) i]; n.curves.has())
            for (const auto& q : n.curves->lane (NoteCurveLane::pitch))
                reach = juce::jmax (reach, std::abs (q.value));
    return reach <= 1200.0f ? 1200.0f : reach <= 2400.0f ? 2400.0f : notecurves::maxPitchCents;
}

float PianoRollComponent::mpeNorm (int lane, float value, float range) const noexcept
{
    return lane == laneMpePitch ? juce::jlimit (0.0f, 1.0f, 0.5f + value / (2.0f * range)) : juce::jlimit (0.0f, 1.0f, value);
}

float PianoRollComponent::mpeValue (int lane, float norm, float range) const noexcept
{
    norm = juce::jlimit (0.0f, 1.0f, norm);
    if (lane != laneMpePitch)
        return norm;
    const auto cents = (norm - 0.5f) * 2.0f * range;
    return std::abs (cents) < range * 0.015f ? 0.0f : std::round (cents); // (snaps to no bend; whole cents)
}

float PianoRollComponent::mpeBase (int lane, const Note& n) noexcept
{
    return lane == laneMpePitch ? 0.0f : lane == laneMpeSlide ? n.modX : mpe::pressureOfModY (n.modY);
}

int PianoRollComponent::mpeNoteAt (int x) const
{
    const auto tick = xToTick (x);
    const auto& notes = currentPattern (engine.getSong()).notes;
    auto best = -1;
    auto bestSelected = false;
    for (auto i : channelNotes())
    {
        const auto& n = notes[(std::size_t) i];
        if (tick < (double) n.start || tick >= (double) (n.start + n.length))
            continue;
        const auto selected = isSelected (i);
        if (best < 0 || (selected && ! bestSelected)
            || (selected == bestSelected && n.start >= notes[(std::size_t) best].start))
        {
            best = i;
            bestSelected = selected;
        }
    }
    return best;
}

int PianoRollComponent::mpePointAt (int note, int lane, juce::Rectangle<int> area, juce::Point<int> p, float range) const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    if (note < 0 || note >= (int) notes.size() || ! notes[(std::size_t) note].curves.has())
        return -1;
    const auto& n = notes[(std::size_t) note];
    const auto usable = (float) area.getHeight() - 8.0f;
    const auto& points = n.curves->lane ((NoteCurveLane) (lane - laneMpePitch));
    auto best = -1;
    auto bestDistance = 6.0f;
    for (int k = 0; k < (int) points.size(); ++k)
    {
        const auto x = (float) tickToX ((double) n.start + (double) points[(std::size_t) k].tick);
        const auto y = (float) area.getBottom() - 2.0f - usable * mpeNorm (lane, points[(std::size_t) k].value, range);
        if (const auto d = juce::jmax (std::abs (x - (float) p.x), std::abs (y - (float) p.y)); d < bestDistance)
        {
            bestDistance = d;
            best = k;
        }
    }
    return best;
}

void PianoRollComponent::paintMpeLane (juce::Graphics& g, juce::Rectangle<int> area, int lane, float range)
{
    using namespace theme::colour;
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area);
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto usable = (float) area.getHeight() - 8.0f;
    const auto yOf = [&] (float norm) { return (float) area.getBottom() - 2.0f - usable * norm; };
    const auto curveLane = (NoteCurveLane) (lane - laneMpePitch);
    if (mpeStacked && lane != laneMpePitch) // (the stacked lanes' dividers)
    {
        g.setColour (border);
        g.drawHorizontalLine (area.getY(), (float) area.getX(), (float) area.getRight());
    }
    if (lane == laneMpePitch) // the "no bend" line, and one per octave
    {
        g.setColour (textPrimary.withAlpha (0.15f));
        g.drawHorizontalLine ((int) yOf (0.5f), (float) area.getX(), (float) area.getRight());
        for (auto c = 1200.0f; c < range; c += 1200.0f)
            for (auto sign : { -1.0f, 1.0f })
            {
                g.setColour (textPrimary.withAlpha (0.06f));
                g.drawHorizontalLine ((int) yOf (mpeNorm (lane, sign * c, range)), (float) area.getX(), (float) area.getRight());
            }
    }

    for (auto i : channelNotes())
    {
        const auto& n = notes[(std::size_t) i];
        const auto x0 = (float) tickToX ((double) n.start), x1 = (float) tickToX ((double) (n.start + n.length));
        if (x1 < (float) area.getX() || x0 > (float) area.getRight())
            continue;
        const auto selected = isSelected (i);
        auto colour = selected ? theme::selectedNoteColour() : theme::noteGroupColour (n.colour, n.velocity);
        if (n.muted)
            colour = noteMuted;
        // the note's length, faintly (where its curve lives)
        g.setColour (colour.withAlpha (selected ? 0.10f : 0.05f));
        g.fillRect (juce::Rectangle<float> (x0, (float) area.getY() + 1.0f, juce::jmax (1.0f, x1 - x0), (float) area.getHeight() - 1.0f));
        const auto& points = n.curves->lane (curveLane);
        const auto base = mpeBase (lane, n);
        if (points.empty()) // (no curve: the note's own value, dashed)
        {
            const auto y = yOf (mpeNorm (lane, base, range));
            const float dash[] = { 3.0f, 3.0f };
            g.setColour (colour.withAlpha (selected ? 0.55f : 0.3f));
            g.drawDashedLine (juce::Line<float> (x0, y, x1, y), dash, 2, 1.0f);
            continue;
        }
        juce::Path path;
        path.startNewSubPath (x0, yOf (mpeNorm (lane, points.front().value, range)));
        for (const auto& q : points)
        {
            if ((double) q.tick > (double) n.length)
                break;
            path.lineTo ((float) tickToX ((double) n.start + (double) q.tick), yOf (mpeNorm (lane, q.value, range)));
        }
        path.lineTo (x1, yOf (mpeNorm (lane, n.curves->valueAt (curveLane, (double) n.length, base), range)));
        g.setColour (colour.withAlpha (selected ? 0.95f : 0.6f));
        g.strokePath (path, juce::PathStrokeType (selected ? 1.6f : 1.2f));
        if (selected || points.size() <= 64) // (a recorded take's many points only on the notes being edited)
            for (const auto& q : points)
                if ((double) q.tick <= (double) n.length)
                {
                    const auto px = (float) tickToX ((double) n.start + (double) q.tick), py = yOf (mpeNorm (lane, q.value, range));
                    g.fillEllipse (px - (selected ? 2.5f : 1.8f), py - (selected ? 2.5f : 1.8f), selected ? 5.0f : 3.6f, selected ? 5.0f : 3.6f);
                }
    }

    if (mpeStacked) // (round 190jd: Live names the stacked lanes in the footer and its left column, not in the lane)
        return;
    // the lane's name and range, top left (as the property lanes write theirs)
    juce::String name = lane == laneMpePitch ? tr ("MPE pitch bend") : lane == laneMpeSlide ? tr ("MPE slide") : tr ("MPE pressure");
    if (lane == laneMpePitch)
        name << "  " << juce::String::fromUTF8 ("\xc2\xb1") << tr ("{0} st", { juce::String (juce::roundToInt (range / 100.0f)) });
    g.setColour (textSecondary.withAlpha (0.8f));
    g.setFont (theme::font (theme::type::caption, true));
    textcache::drawText (g, name, area.reduced (8, 3).removeFromTop (14), juce::Justification::topLeft, true);
}

void PianoRollComponent::paintMpePitchOnNotes (juce::Graphics& g, juce::Rectangle<int> grid)
{
    // as Live's MPE view: the note's pitch over its key row, one row per semitone (its fine pitch included)
    using namespace theme::colour;
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (grid);
    const auto& notes = currentPattern (engine.getSong()).notes;
    for (auto i : channelNotes())
    {
        const auto& n = notes[(std::size_t) i];
        if (! n.curves.has() || n.curves->lane (NoteCurveLane::pitch).empty())
            continue;
        const auto x0 = (float) tickToX ((double) n.start), x1 = (float) tickToX ((double) (n.start + n.length));
        if (x1 < (float) grid.getX() || x0 > (float) grid.getRight())
            continue;
        const auto centre = (float) keyToY (n.key) + (float) rowHeight * 0.5f;
        const auto yOf = [&] (float cents) { return centre - (n.finePitch + cents) / 100.0f * (float) rowHeight; };
        const auto& points = n.curves->lane (NoteCurveLane::pitch);
        juce::Path path;
        path.startNewSubPath (x0, yOf (points.front().value));
        for (const auto& q : points)
        {
            if ((double) q.tick > (double) n.length)
                break;
            path.lineTo ((float) tickToX ((double) n.start + (double) q.tick), yOf (q.value));
        }
        path.lineTo (x1, yOf (n.curves->valueAt (NoteCurveLane::pitch, (double) n.length, 0.0f)));
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (path, juce::PathStrokeType (2.6f));
        g.setColour ((isSelected (i) ? accentHover.brighter (0.4f) : textPrimary).withAlpha (0.9f));
        g.strokePath (path, juce::PathStrokeType (1.3f));
    }
}

void PianoRollComponent::editNoteCurves (int note, const std::function<void (Note&)>& edit)
{
    editNotes ([note, &edit] (Pattern& p) {
        if (note >= 0 && note < (int) p.notes.size())
            edit (p.notes[(std::size_t) note]);
    });
}

bool PianoRollComponent::mpeMouseDown (const juce::MouseEvent& e)
{
    juce::Rectangle<int> area;
    const auto lane = mpeLaneAt (e.getPosition(), &area);
    if (lane == 0)
        return mpeStacked; // (round 190jd: the MPE tab's footer under the lanes takes the press)
    mpeDragLane = lane;
    mpeDragRange = mpePitchRange();
    lastMpeX = e.x;
    lastMpeY = e.y;
    mpeDragNote = mpeNoteAt (e.x);
    mpeDragPoint = -1;
    if (mpeStacked && mpeFocusLane != lane)
    {
        mpeFocusLane = lane; // (the footer names the lane edited last, as Live's)
        repaint (mpeFooterArea());
    }
    if (mpeGhost.x >= 0.0f)
        updateMpeGhost ({ -1, -1 });
    if (mpeDragNote < 0)
        return true; // (no note there: nothing to draw on)
    if (! isMpeLane (lane)) // round 190jd: the MPE tab's Velocity / Release Velocity lanes: the note under the mouse
    {
        if (! e.mods.isLeftButtonDown())
            return true;
        drag = Drag::mpeValue;
        mpeMouseDrag (e);
        return true;
    }
    const auto curveLane = (NoteCurveLane) (lane - laneMpePitch);
    const auto& n = currentPattern (engine.getSong()).notes[(std::size_t) mpeDragNote];
    const auto norm = (float) (area.getBottom() - 2 - e.y) / (float) juce::jmax (1, area.getHeight() - 8);
    const auto value = mpeValue (lane, norm, mpeDragRange);
    const auto tick = juce::jlimit (0.0, (double) n.length, xToTick (e.x) - (double) n.start);
    const auto base = mpeBase (lane, n);

    if (e.mods.isAltDown() && e.mods.isLeftButtonDown()) // Alt+click: the note's lane back to its own value
    {
        editNoteCurves (mpeDragNote, [curveLane] (Note& m) { notecurves::clearLane (m.curves, curveLane); });
        mpeDragNote = -1;
        return true;
    }
    if (e.mods.isRightButtonDown()) // right-drag erases the points it crosses
    {
        drag = Drag::mpeErase;
        editNoteCurves (mpeDragNote, [curveLane, tick] (Note& m) { notecurves::erase (m.curves, curveLane, tick - 1.0, tick + 1.0); });
        return true;
    }
    if (mpeStacked && ! drawmode::isOn())
    {
        // round 190jd, Live 12.4's pointer (q3-live-mpe-3…5): a point is dragged, a click ON the line adds a point there
        // (and drags it), a click off the line does nothing; Draw Mode (B) draws
        const auto hit = mpeLaneHit (mpeDragNote, lane, area, e.getPosition(), mpeDragRange);
        if (hit.hit == mpetab::Hit::point)
        {
            drag = Drag::mpePoint;
            mpeDragPoint = hit.index;
            return true;
        }
        if (hit.hit != mpetab::Hit::line)
            return true;
        const auto onLine = n.curves.has() ? n.curves->valueAt (curveLane, tick, base) : base;
        mpeCreatedAt = juce::Time::getMillisecondCounter();
        auto added = -1;
        editNoteCurves (mpeDragNote, [curveLane, tick, onLine, base, &added] (Note& m) { added = notecurves::addPoint (m.curves, curveLane, tick, onLine, base); });
        drag = Drag::mpePoint;
        mpeDragPoint = added;
        lastMpeY = juce::roundToInt (hit.lineY); // (the point starts on the line; the drag moves it from there)
        return true;
    }
    if (const auto point = mpePointAt (mpeDragNote, lane, area, e.getPosition(), mpeDragRange); point >= 0)
    {
        drag = Drag::mpePoint; // (a point: dragged)
        mpeDragPoint = point;
        return true;
    }
    drag = Drag::mpeDraw; // (elsewhere: drawing starts with a point here)
    mpeCreatedAt = juce::Time::getMillisecondCounter();
    editNoteCurves (mpeDragNote, [curveLane, tick, value, base] (Note& m) { notecurves::addPoint (m.curves, curveLane, tick, value, base); });
    return true;
}

bool PianoRollComponent::mpeMouseDrag (const juce::MouseEvent& e)
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    if (drag == Drag::mpeValue) // round 190jd: the note under the mouse takes the value (a selected one first)
    {
        juce::Rectangle<int> area;
        for (const auto& [r, id] : mpeLaneAreas())
            if (id == mpeDragLane)
                area = r;
        const auto note = mpeNoteAt (e.x);
        if (area.isEmpty() || note < 0)
            return true;
        mpeDragNote = note;
        const auto v = juce::jlimit (0.0f, 1.0f, (float) (area.getBottom() - 2 - e.y) / (float) juce::jmax (1, area.getHeight() - 8));
        const auto lane = mpeDragLane;
        editNotes ([note, lane, v] (Pattern& p) {
            if (note >= 0 && note < (int) p.notes.size())
                setMpeValueLaneValue (lane, p.notes[(std::size_t) note], v);
        });
        return true;
    }
    if (mpeDragNote < 0 || mpeDragNote >= (int) notes.size())
        return true;
    if (drag == Drag::mpeBend) // round 190jd: a pitch point on the note, one key row a semitone (Live: "0 st", "1 st" …)
    {
        const auto& n = notes[(std::size_t) mpeDragNote];
        const auto tick = juce::jlimit (0.0, (double) n.length, xToTick (e.x) - (double) n.start);
        const auto cents = mpetab::bendCents (mpeBendStart, (float) (e.y - mpeBendY0), (float) rowHeight, e.mods.isShiftDown());
        const auto point = mpeDragPoint;
        editNoteCurves (mpeDragNote, [point, tick, cents] (Note& m) { notecurves::movePoint (m.curves, NoteCurveLane::pitch, point, tick, cents); });
        lastMpeX = e.x;
        lastMpeY = e.y;
        return true;
    }
    juce::Rectangle<int> area;
    for (const auto& [r, id] : mpeLaneAreas())
        if (id == mpeDragLane)
            area = r;
    if (area.isEmpty())
        return true;
    const auto& n = notes[(std::size_t) mpeDragNote];
    const auto lane = mpeDragLane;
    const auto curveLane = (NoteCurveLane) (lane - laneMpePitch);
    const auto valueAtY = [&] (int y) { return mpeValue (lane, (float) (area.getBottom() - 2 - y) / (float) juce::jmax (1, area.getHeight() - 8), mpeDragRange); };
    const auto tickAtX = [&] (int x) { return juce::jlimit (0.0, (double) n.length, xToTick (x) - (double) n.start); };
    const auto t0 = tickAtX (lastMpeX), t1 = tickAtX (e.x);
    const auto v0 = valueAtY (lastMpeY), v1 = valueAtY (e.y);
    const auto base = mpeBase (lane, n);
    if (drag == Drag::mpePoint)
    {
        const auto point = mpeDragPoint;
        editNoteCurves (mpeDragNote, [curveLane, point, t1, v1] (Note& m) { notecurves::movePoint (m.curves, curveLane, point, t1, v1); });
    }
    else if (drag == Drag::mpeDraw)
    {
        // (one point every 3 pixels along the drag)
        const auto step = juce::jmax (1.0, 3.0 / juce::jmax (1.0e-9, pixelsPerTick));
        editNoteCurves (mpeDragNote, [=] (Note& m) { notecurves::drawLine (m.curves, curveLane, t0, v0, t1, v1, step, base); });
    }
    else
        editNoteCurves (mpeDragNote, [=] (Note& m) { notecurves::erase (m.curves, curveLane, juce::jmin (t0, t1) - 1.0, juce::jmax (t0, t1) + 1.0); });
    lastMpeX = e.x;
    lastMpeY = e.y;
    return true;
}

bool PianoRollComponent::mpeDoubleClick (const juce::MouseEvent& e)
{
    juce::Rectangle<int> area;
    const auto lane = mpeLaneAt (e.getPosition(), &area);
    if (lane == 0 || e.mods.isRightButtonDown() || ! isMpeLane (lane)) // (round 190jd: Velocity / Release Velocity have no points)
        return lane != 0 || mpeStacked;
    // the first click of this double click drew the point: that was adding it, not deleting it
    if (juce::Time::getMillisecondCounter() - mpeCreatedAt < 800)
        return true;
    const auto note = mpeNoteAt (e.x);
    const auto range = mpePitchRange();
    if (const auto point = mpePointAt (note, lane, area, e.getPosition(), range); point >= 0)
    {
        const auto curveLane = (NoteCurveLane) (lane - laneMpePitch);
        editNoteCurves (note, [curveLane, point] (Note& m) { notecurves::removePoint (m.curves, curveLane, point); });
    }
    return true;
}
// --- the MPE tab as Live 12.4's (round 190jd; core/MpeTab.h, /mnt/e/lynx-work/livecheck190iw/ANSWERS.md Q3) -----------

int PianoRollComponent::mpeLaneIdOf (mpetab::Lane lane) noexcept
{
    switch (lane)
    {
        case mpetab::Lane::slide: return laneMpeSlide;
        case mpetab::Lane::pressure: return laneMpePressure;
        case mpetab::Lane::velocity: return laneVelocity;
        case mpetab::Lane::releaseVelocity: return laneRelease;
    }
    return laneMpePressure;
}

float PianoRollComponent::mpeValueLaneValue (int lane, const Note& n) noexcept
{
    return lane == laneRelease ? n.release : n.velocity;
}

void PianoRollComponent::setMpeValueLaneValue (int lane, Note& n, float v) noexcept
{
    v = std::round (juce::jlimit (0.0f, 1.0f, v) * 127.0f) / 127.0f; // (Live's whole velocity steps)
    if (lane == laneRelease)
        n.release = v;
    else
        n.velocity = juce::jmax (1.0f / 127.0f, v); // (a note keeps a velocity of at least 1, as Live's)
}

void PianoRollComponent::setMpeLanesForSnapshot (mpetab::LaneSet lanes)
{
    mpeShownLanes = lanes == 0 ? mpetab::defaultLanes : lanes;
    resized();
    repaint();
}

juce::Rectangle<int> PianoRollComponent::mpeFooterArea() const
{
    if (! mpeStacked)
        return {};
    const auto lane = velocityArea();
    return { 0, lane.getBottom() - mpetab::footerHeight, lane.getRight(), mpetab::footerHeight };
}

juce::PopupMenu PianoRollComponent::mpeLaneMenu()
{
    // Live 12.4's ▾ button (q3-live-mpe-show-lane-menu.png): "Show Lane:" and four check items, several at once
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Show Lane:"));
    const std::pair<mpetab::Lane, juce::String> items[] { { mpetab::Lane::slide, tr ("Slide") },
                                                          { mpetab::Lane::pressure, tr ("Pressure") },
                                                          { mpetab::Lane::velocity, tr ("Velocity") },
                                                          { mpetab::Lane::releaseVelocity, tr ("Release Velocity") } };
    for (const auto& [lane, name] : items)
    {
        const auto shown = mpetab::shows (mpeShownLanes, lane);
        // (the last lane shown stays: the menu greys it out)
        const auto enabled = ! shown || mpetab::countOf (mpeShownLanes) > 1;
        menu.addItem (name, enabled, shown, [safe = juce::Component::SafePointer<PianoRollComponent> (this), lane] {
            if (safe == nullptr)
                return;
            mpeShownLanes = mpetab::toggled (mpeShownLanes, lane);
            const auto id = mpeLaneIdOf (lane);
            if (mpetab::shows (mpeShownLanes, lane))
                safe->mpeFocusLane = id;
            else if (safe->mpeFocusLane == id)
                safe->mpeFocusLane = mpeLaneIdOf (mpetab::shownLanes (mpeShownLanes).back());
            safe->resized();
            safe->repaint();
        });
    }
    return menu;
}

mpetab::HitResult PianoRollComponent::mpeLaneHit (int note, int lane, juce::Rectangle<int> area, juce::Point<int> p, float range) const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    if (note < 0 || note >= (int) notes.size() || ! isMpeLane (lane))
        return {};
    const auto& n = notes[(std::size_t) note];
    const auto usable = (float) area.getHeight() - 8.0f;
    const auto yOf = [&] (float v) { return (float) area.getBottom() - 2.0f - usable * mpeNorm (lane, v, range); };
    const auto curveLane = (NoteCurveLane) (lane - laneMpePitch);
    const auto base = mpeBase (lane, n);
    const auto x0 = (float) tickToX ((double) n.start), x1 = (float) tickToX ((double) (n.start + n.length));
    std::vector<mpetab::Px> points, line;
    if (n.curves.has() && ! n.curves->lane (curveLane).empty())
    {
        const auto& q = n.curves->lane (curveLane);
        line.push_back ({ x0, yOf (q.front().value) });
        for (const auto& k : q)
        {
            if ((double) k.tick > (double) n.length)
                break;
            const mpetab::Px px { (float) tickToX ((double) n.start + (double) k.tick), yOf (k.value) };
            points.push_back (px);
            line.push_back (px);
        }
        line.push_back ({ x1, yOf (n.curves->valueAt (curveLane, (double) n.length, base)) });
    }
    else
        line = { { x0, yOf (base) }, { x1, yOf (base) } }; // (no curve: the note's own value, the dashed line)
    return mpetab::hitTest (points, line, x0, x1, { (float) p.x, (float) p.y });
}

std::pair<int, int> PianoRollComponent::mpePitchPointAt (juce::Point<int> p) const
{
    const auto& notes = currentPattern (engine.getSong()).notes;
    for (auto i : channelNotes())
    {
        const auto& n = notes[(std::size_t) i];
        if (! isSelected (i) || ! n.curves.has())
            continue;
        const auto& q = n.curves->lane (NoteCurveLane::pitch);
        std::vector<mpetab::Px> points;
        const auto centre = (float) keyToY (n.key) + (float) rowHeight * 0.5f;
        for (const auto& k : q)
            if ((double) k.tick <= (double) n.length)
                points.push_back ({ (float) tickToX ((double) n.start + (double) k.tick), centre - (n.finePitch + k.value) / 100.0f * (float) rowHeight });
        if (const auto hit = mpetab::hitTest (points, {}, 0.0f, 0.0f, { (float) p.x, (float) p.y }); hit.hit == mpetab::Hit::point)
            return { i, hit.index };
    }
    return { -1, -1 };
}

bool PianoRollComponent::mpePitchMouseDown (const juce::MouseEvent& e, int hit, bool onEdge)
{
    // Live 12.4 (q3-live-mpe-1, -6): a selected note's pitch point is dragged up / down in semitones; a click on a selected
    // note adds a pitch point there (the curve's value, "0 st" on a plain note); an unselected note is selected and moved
    // as in the Notes tab
    if (e.mods.isShiftDown() || flmods::ctrl (e.mods) || e.mods.isAltDown() || ! gridArea().contains (e.getPosition()))
        return false;
    const auto tool = tools.getTool();
    if (tool != EditTool::pencil && tool != EditTool::lasso)
        return false;
    const auto grabbed = mpePitchPointAt (e.getPosition());
    auto note = grabbed.first, point = grabbed.second;
    const auto& notes = currentPattern (engine.getSong()).notes;
    if (note < 0)
    {
        if (hit < 0 || onEdge || ! isSelected (hit))
            return false;
        const auto& n = notes[(std::size_t) hit];
        const auto tick = juce::jlimit (0.0, (double) n.length, xToTick (e.x) - (double) n.start);
        const auto value = n.curves.has() ? n.curves->valueAt (NoteCurveLane::pitch, tick, 0.0f) : 0.0f;
        note = hit;
        editNoteCurves (note, [tick, value, &point] (Note& m) { point = notecurves::addPoint (m.curves, NoteCurveLane::pitch, tick, value, 0.0f); });
        mpeCreatedAt = juce::Time::getMillisecondCounter();
    }
    const auto& after = currentPattern (engine.getSong()).notes;
    if (note < 0 || note >= (int) after.size() || ! after[(std::size_t) note].curves.has())
        return true;
    const auto& q = after[(std::size_t) note].curves->lane (NoteCurveLane::pitch);
    if (point < 0 || point >= (int) q.size())
        return true;
    drag = Drag::mpeBend;
    mpeDragNote = note;
    mpeDragPoint = point;
    mpeBendStart = q[(std::size_t) point].value;
    mpeBendY0 = e.y;
    lastMpeX = e.x;
    lastMpeY = e.y;
    return true;
}

bool PianoRollComponent::mpePitchDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isRightButtonDown() || flmods::ctrl (e.mods))
        return false;
    // the first click of this double click added the point: that was adding it, not deleting it
    if (juce::Time::getMillisecondCounter() - mpeCreatedAt < 800)
        return true;
    if (const auto grabbed = mpePitchPointAt (e.getPosition()); grabbed.first >= 0)
    {
        const auto point = grabbed.second;
        editNoteCurves (grabbed.first, [point] (Note& m) { notecurves::removePoint (m.curves, NoteCurveLane::pitch, point); });
        return true;
    }
    bool rightEdge = false, leftEdge = false;
    const auto hit = noteAt (e.x, e.y, rightEdge, leftEdge);
    return hit >= 0 && isSelected (hit); // (a selected note's body is the pitch editor here: no note properties)
}

juce::Rectangle<int> PianoRollComponent::mpeGhostBounds() const
{
    if (mpeGhost.x < 0.0f)
        return {};
    return juce::Rectangle<int> (juce::roundToInt (mpeGhost.x) - 6, juce::roundToInt (mpeGhost.y) - 22, 48, 30);
}

void PianoRollComponent::updateMpeGhost (juce::Point<int> p)
{
    juce::Point<float> ghost { -1.0f, -1.0f };
    juce::String text;
    juce::Rectangle<int> area;
    if (mpeStacked && drag == Drag::none && velocityArea().contains (p) && ! drawmode::isOn())
        if (const auto lane = mpeLaneAt (p, &area); isMpeLane (lane))
            if (const auto note = mpeNoteAt (p.x); note >= 0)
            {
                const auto hit = mpeLaneHit (note, lane, area, p, mpePitchRange());
                if (hit.hit == mpetab::Hit::line)
                {
                    ghost = { (float) p.x, hit.lineY };
                    const auto norm = juce::jlimit (0.0f, 1.0f, ((float) area.getBottom() - 2.0f - hit.lineY) / (float) juce::jmax (1, area.getHeight() - 8));
                    const auto v = mpeValue (lane, norm, mpePitchRange());
                    text = juce::String (juce::roundToInt (lane == laneMpeSlide ? (float) mpe::timbreOfModX (v) : v * 127.0f));
                }
            }
    if (ghost == mpeGhost && text == mpeGhostText)
        return;
    const auto before = mpeGhostBounds();
    mpeGhost = ghost;
    mpeGhostText = text;
    // (only the two small boxes: the old ghost and the new one)
    if (! before.isEmpty())
        repaint (before);
    if (const auto now = mpeGhostBounds(); ! now.isEmpty())
        repaint (now);
}

juce::String PianoRollComponent::hoverMpeLineForSnapshot (int laneId, double tick)
{
    for (const auto& [area, id] : mpeLaneAreas())
        if (id == laneId)
            for (auto y = area.getY(); y < area.getBottom(); ++y)
            {
                updateMpeGhost ({ juce::roundToInt (tickToX (tick)), y });
                if (mpeGhost.x >= 0.0f)
                    return mpeGhostText;
            }
    return {};
}

void PianoRollComponent::paintMpeValueLane (juce::Graphics& g, juce::Rectangle<int> area, int lane)
{
    // Live's Velocity / Release Velocity lanes in the MPE tab: one stem per note, its value at the top (a dot)
    using namespace theme::colour;
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area);
    g.setColour (border);
    g.drawHorizontalLine (area.getY(), (float) area.getX(), (float) area.getRight());
    const auto& notes = currentPattern (engine.getSong()).notes;
    const auto usable = (float) area.getHeight() - 8.0f;
    for (auto i : channelNotes())
    {
        const auto& n = notes[(std::size_t) i];
        const auto x = (float) tickToX ((double) n.start);
        if (x < (float) area.getX() - 4.0f || x > (float) area.getRight() + 4.0f)
            continue;
        const auto selected = isSelected (i);
        auto colour = selected ? theme::selectedNoteColour() : theme::noteGroupColour (n.colour, n.velocity);
        if (n.muted)
            colour = noteMuted;
        const auto y = (float) area.getBottom() - 2.0f - usable * mpeValueLaneValue (lane, n);
        g.setColour (colour.withAlpha (selected ? 0.95f : 0.6f));
        g.fillRect (juce::Rectangle<float> (x, y, 1.0f, (float) area.getBottom() - y));
        g.drawEllipse (x - 2.5f, y - 2.5f, 5.0f, 5.0f, 1.2f);
    }
}

void PianoRollComponent::paintMpeTabFrame (juce::Graphics& g)
{
    // Live 12.4's MPE tab around the stacked lanes (q3-pair-live-vs-lynx-mpe-tab.png): the key column shows each lane's
    // icon (Slide ⇕, Pressure ↓) and scale (127 / 0; Pressure 127 / 64 / 0); the footer row the ▾ "Show Lane" button and
    // the focused lane's name; over a lane's line, the ghost point with its value
    using namespace theme::colour;
    const auto lanes = mpeLaneAreas();
    const auto font = theme::font (theme::type::caption);
    for (const auto& [area, id] : lanes)
    {
        const juce::Rectangle<int> column { 0, area.getY(), keyboardWidth, area.getHeight() };
        if (! g.clipRegionIntersects (column))
            continue;
        g.setColour (border);
        g.drawHorizontalLine (column.getY(), 0.0f, (float) keyboardWidth);
        g.setColour (textSecondary.withAlpha (0.85f));
        // the icon, left
        {
            const auto c = juce::Point<float> (9.0f, (float) column.getCentreY());
            juce::Path icon;
            if (id == laneMpeSlide) // ⇕
            {
                icon.addTriangle (c.x - 3.0f, c.y - 2.0f, c.x + 3.0f, c.y - 2.0f, c.x, c.y - 6.0f);
                icon.addTriangle (c.x - 3.0f, c.y + 2.0f, c.x + 3.0f, c.y + 2.0f, c.x, c.y + 6.0f);
                icon.addRectangle (c.x - 0.5f, c.y - 2.0f, 1.0f, 4.0f);
            }
            else if (id == laneMpePressure) // ↓
            {
                icon.addRectangle (c.x - 0.5f, c.y - 6.0f, 1.0f, 8.0f);
                icon.addTriangle (c.x - 3.5f, c.y + 1.0f, c.x + 3.5f, c.y + 1.0f, c.x, c.y + 6.0f);
            }
            else // Velocity / Release Velocity: a stem with its dot
            {
                icon.addRectangle (c.x - 0.5f, c.y - 3.0f, 1.0f, 9.0f);
                icon.addEllipse (c.x - 2.5f, c.y - 6.0f, 5.0f, 5.0f);
            }
            g.fillPath (icon);
        }
        // the scale, right-aligned against the lane with its ticks
        const auto usable = (float) area.getHeight() - 8.0f;
        const auto yOf = [&] (float norm) { return (float) area.getBottom() - 2.0f - usable * norm; };
        std::vector<std::pair<float, const char*>> marks { { 1.0f, "127" }, { 0.0f, "0" } };
        if (id == laneMpePressure && area.getHeight() >= 36)
            marks.insert (marks.begin() + 1, { 0.5f, "64" });
        g.setFont (font);
        for (const auto& [norm, label] : marks)
        {
            const auto y = yOf (norm);
            g.setColour (textSecondary.withAlpha (0.5f));
            g.fillRect (juce::Rectangle<float> ((float) keyboardWidth - 5.0f, std::round (y), 4.0f, 1.0f));
            g.setColour (textSecondary.withAlpha (0.85f));
            const juce::Rectangle<float> box ((float) keyboardWidth - 36.0f, y - 6.0f, 29.0f, 12.0f);
            textcache::drawText (g, label, box.toNearestInt(), juce::Justification::centredRight, false);
        }
        g.setColour (textSecondary.withAlpha (0.4f));
        g.fillRect ((float) keyboardWidth - 2.0f, yOf (1.0f), 1.0f, yOf (0.0f) - yOf (1.0f) + 1.0f);
    }

    // the footer: ▾ and the focused lane's name (Live: "▾ Slide", "▾ Pressure")
    if (const auto footer = mpeFooterArea(); ! footer.isEmpty() && g.clipRegionIntersects (footer))
    {
        g.setColour (bg2);
        g.fillRect (footer);
        g.setColour (border);
        g.drawHorizontalLine (footer.getY(), 0.0f, (float) footer.getRight());
        const auto cy = (float) footer.getCentreY();
        juce::Path arrow;
        arrow.addTriangle (6.0f, cy - 2.0f, 13.0f, cy - 2.0f, 9.5f, cy + 2.5f);
        g.setColour (textSecondary);
        g.fillPath (arrow);
        auto focus = mpeFocusLane;
        auto found = false;
        for (const auto& lane : lanes)
            found = found || lane.second == focus;
        if (! found && ! lanes.empty())
            focus = lanes.back().second;
        const auto name = focus == laneMpeSlide ? tr ("Slide") : focus == laneMpePressure ? tr ("Pressure")
                        : focus == laneRelease ? tr ("Release Velocity") : tr ("Velocity");
        g.setFont (font);
        textcache::drawText (g, name, footer.withTrimmedLeft (18).withWidth (juce::jmax (40, keyboardWidth + 120)), juce::Justification::centredLeft, true);
    }

    // the ghost point on the hovered line, with its value (Live: "63", "15")
    if (mpeGhost.x >= 0.0f && g.clipRegionIntersects (mpeGhostBounds()))
    {
        g.setColour (accentHover.withAlpha (theme::alpha::strong));
        g.drawEllipse (mpeGhost.x - 3.0f, mpeGhost.y - 3.0f, 6.0f, 6.0f, 1.2f);
        const juce::Rectangle<float> tag (mpeGhost.x + 4.0f, mpeGhost.y - 20.0f, 26.0f, 14.0f);
        g.setColour (bg0.withAlpha (0.9f));
        g.fillRoundedRectangle (tag, 2.0f);
        g.setColour (textPrimary);
        g.setFont (font);
        textcache::drawText (g, mpeGhostText, tag.toNearestInt(), juce::Justification::centred, false);
    }
}
#include "ui/PianoRollAccessibility190zp.inc" // round 190zp-c (K-a11yScreenReader d5a8e4)
} // namespace lynx
