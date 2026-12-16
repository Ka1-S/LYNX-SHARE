#include "ui/NoteToolDialogs.h"
#include "engine/SafeText.h"
#include "core/NoteNames.h"

#include <limits>
#include <map>
#include <optional>
#include <string_view>

#include "core/FlArpeggiator.h"
#include "core/NoteTools.h"
#include "core/PianoRollTools.h"
#include "core/ScaleDetect.h"
#include "engine/FlStudio.h"
#include "ui/ChordStripView.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

namespace lynx
{
namespace
{
// FL's naming, as the piano roll beside it (round 149): key 60 = C5
juce::String keyName (int key)
{
    return juce::String (notenames::keyName (key)); // Settings › General › Note names (round 165f)
}

juce::StringArray pitchClassNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

juce::String percent (double v)
{
    return juce::String (juce::roundToInt (v * 100.0)) + "%";
}

juce::String signedPercent (double v)
{
    return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100.0)) + "%";
}

juce::String stepsText (double steps)
{
    return juce::String (steps, steps < 10.0 ? 2 : 0) + " " + tr ("steps");
}

// --- the user's FL Studio data (score templates, chord presets), read only -----------------------

FlStudioInstall flInstall() { return findFlStudio(); } // (round 190rh: Settings can change it)

juce::File flData (const juce::String& relative)
{
    return flInstall().installDir.getChildFile ("Data").getChildFile (relative);
}

// FL's .fsc files of a folder (recursive), named by their path inside it
struct ScoreFolder
{
    juce::StringArray names;
    std::vector<juce::File> files;

    explicit ScoreFolder (const juce::String& folder)
    {
        const auto dir = flData ("Patches/Scores/" + folder);

        if (! dir.isDirectory())
            return;

        auto found = dir.findChildFiles (juce::File::findFiles, true, "*.fsc");
        std::sort (found.begin(), found.end(), [] (const juce::File& a, const juce::File& b) {
            return a.getFullPathName().compareNatural (b.getFullPathName()) < 0;
        });

        for (const auto& f : found)
        {
            names.add (f.getRelativePathFrom (dir).upToLastOccurrenceOf (".", false, false).replaceCharacter ('\\', '/'));
            files.push_back (f);
        }
    }

    std::optional<prtools::Score> load (int index) const
    {
        if (index < 0 || index >= (int) files.size())
            return std::nullopt;

        juce::MemoryBlock data;
        if (! files[(std::size_t) index].loadFileAsData (data))
            return std::nullopt;

        auto score = prtools::parseScore ({ static_cast<const std::uint8_t*> (data.getData()), data.getSize() });
        if (score)
            score->name = names[index].toStdString();
        return score;
    }
};

const ScoreFolder& scoreFolder (const juce::String& folder)
{
    static std::map<juce::String, std::unique_ptr<ScoreFolder>> cache;
    auto& slot = cache[folder];
    if (slot == nullptr)
        slot = std::make_unique<ScoreFolder> (folder);
    return *slot;
}

juce::String readChordToolFile (const juce::String& name)
{
    const auto f = flInstall().installDir.getChildFile ("System/Tools/Chord progression/Chords").getChildFile (name);
    return f.existsAsFile() ? f.loadFileAsString() : juce::String();
}

const std::vector<prtools::ProgressionPreset>& progressionPresets()
{
    static const std::vector<prtools::ProgressionPreset> list = [] {
        auto installed = prtools::parseProgressionPresets (readChordToolFile ("presets.cpt").toStdString());
        return installed.empty() ? prtools::builtInProgressions() : installed;
    }();
    return list;
}

const std::vector<prtools::RhythmPreset>& rhythmPresets()
{
    static const std::vector<prtools::RhythmPreset> list = [] {
        auto installed = prtools::parseRhythmPresets (readChordToolFile ("rhythm_presets.cpt").toStdString());
        if (installed.empty())
            installed = { { "Half bars", ">------->-------" }, { "Quarter notes", ">--->--->--->---" },
                          { "Offbeat", "-->--->--->--->-" }, { "Push", ">-->---->-->----" } };
        return installed;
    }();
    return list;
}

// --- the panel -------------------------------------------------------------------------------------

struct Control
{
    enum Kind { slider, choice, toggle, text, header };

    Control (Kind k = slider, juce::String n = {}, double min = 0.0, double max = 1.0, double step = 0.01, double init = 0.0,
             std::function<juce::String (double)> f = {}, juce::StringArray items = {}, juce::String initText = {})
        : kind (k), name (std::move (n)), minimum (min), maximum (max), interval (step), initial (init), format (std::move (f)),
          choices (std::move (items)), initialText (std::move (initText))
    {
    }

    Kind kind;
    juce::String name;
    double minimum, maximum, interval, initial;
    std::function<juce::String (double)> format;
    juce::StringArray choices;
    juce::String initialText;
    std::function<void()> onChange; // runs before the preview (presets that set other controls)
    // a slider's right-click menu of fixed values (FL's wheel popup menus, e.g. the LFO tool's SpeedWheelMenu)
    std::vector<std::pair<juce::String, double>> presets;
    // (round 190ct) a toggle in a radio group (FL's radio pairs, e.g. Flip horizontally / vertically): 0 = none
    int radioGroup = 0;
    // (round 190ct) shares the row of the control before it, to its right (FL's "Key / scale" row: key + list)
    bool joinPrevious = false;
    int indent = 0; // pixels the label moves right (an option that belongs to the row above, as FL draws it)
    // (round 190vq, issue #411) a slider drawn as FL's knob: its value pops up while it turns. Knobs that follow one another
    // with joinPrevious share one row (FL's chopper "Levels" row), each with its name under it in small capitals
    bool knob = false;
    // (round 190ct) fills a choice box itself (headings and separators, as FL's chord / scale list); the selected
    // index counts the items only
    std::function<void (juce::ComboBox&)> fill;
};

// A slider whose right-click opens a menu of fixed values (round 190bw).
class PresetSlider final : public juce::Slider
{
public:
    using juce::Slider::Slider;
    std::vector<std::pair<juce::String, double>> presets;

    juce::PopupMenu presetMenu()
    {
        juce::PopupMenu menu;
        for (const auto& [text, v] : presets)
            menu.addItem (text, [safe = juce::Component::SafePointer<PresetSlider> (this), v = v] {
                if (safe != nullptr)
                    safe->setValue (v, juce::sendNotificationSync);
            });
        return menu;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && ! presets.empty())
        {
            presetMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }
        juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! (e.mods.isPopupMenu() && ! presets.empty()))
            juce::Slider::mouseDrag (e);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! (e.mods.isPopupMenu() && ! presets.empty()))
            juce::Slider::mouseUp (e);
    }
};

class NoteToolPanel final : public juce::Component
{
public:
    NoteToolPanel (AudioEngine& e, NoteTool t, std::vector<int> i, std::int64_t g)
        : engine (e), tool (t), indices (std::move (i)), grid (juce::jmax<std::int64_t> (1, g))
    {
        const auto& song = engine.getSong();
        patternIndex = song.currentPattern;
        originals = song.patterns[(std::size_t) patternIndex].notes;
        channel = engine.getSelectedChannel();
        bpm = song.bpm;
        meter = song.meter();
        buildControls();
        if (tool == NoteTool::chordProgression)
            initChordTool();

        title.setText (tr (noteToolTitle (tool)), juce::dontSendNotification);
        ui::dialog::styleTitle (title); // (round 190oo, WG-6: the one dialog title row, centred, 44 px)
        addAndMakeVisible (title);
        info.setFont (theme::font (theme::type::small));
        info.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (info);
        updateInfo();

        for (auto* b : { &acceptButton, &resetButton, &cancelButton })
            addAndMakeVisible (b);

        ui::dialog::styleButton (acceptButton, true); // (WG-6: Reset | Cancel | Accept, the one accent button at the far right)
        acceptButton.onClick = [this] { accept(); };
        resetButton.onClick = [this] { resetControls(); };
        if (tool == NoteTool::riffMachine) // (round 190vt: FL's "Start over" hint on the button that does it here)
            resetButton.setTooltip (tr ("Reset all steps"));
        cancelButton.onClick = [this] { close(); };

        if (hasExtraButton())
        {
            extraButton.setButtonText (tool == NoteTool::riffMachine ? tr ("Throw dice")
                                       : tool == NoteTool::chordProgression ? tr ("Generate")
                                                                            : tr ("New variation"));
            extraButton.onClick = [this] { extraAction(); };
            if (tool == NoteTool::riffMachine) // (round 190vt, QW-F14: FL's hints)
                extraButton.setTooltip (tr ("Randomize all steps"));
            addAndMakeVisible (extraButton);
        }

        int height = 92 + 44 + titleGrowth + (hasExtraButton() ? rowHeight : 0);
        for (const auto& c : controls)
            height += c.kind == Control::header ? headerHeight : c.joinPrevious ? 0 : c.knob ? knobRowHeight : rowHeight;
        if (stripView != nullptr) // (round 190kd: FL's chord viewer above the options, as wide as FL's tool)
            height += stripView->preferredHeight() + 6;

        // round 190oo (design review 2, WG-13): the label column takes the width its translations need (de "Nächsten Akkord
        // automatisch lernen", ru "Автоматически учить следующий аккорд" were squeezed into 134 px), up to 260 px; the panel
        // grows by what it adds. English keeps its 150 px column.
        if (i18n::current() != "en")
            for (std::size_t c = 0; c < controls.size(); ++c)
                if (controls[c].kind != Control::header && ! controls[c].joinPrevious)
                    labelColumn = juce::jlimit (labelColumn, 260, theme::labelColumnWidth ({ labels[c].get() }, 0, 400) + controls[c].indent);
        setSize ((stripView != nullptr ? 720 : 440) + labelColumn - 150, height);
        preview();
    }

    ~NoteToolPanel() override
    {
        if (! accepted)
            restore();
    }

    std::function<void()> onFinished;

    // round 190jv (--prshot190jv): picks the item of the choice `name` whose text starts with `item`, as a click would
    // (the preview follows); false when there is no such control or item
    bool chooseForSnapshot (const juce::String& name, const juce::String& item)
    {
        for (std::size_t c = 0; c < controls.size(); ++c)
            if (controls[c].kind == Control::choice && controls[c].name == name)
                if (auto* box = dynamic_cast<juce::ComboBox*> (editors[c].get()))
                    for (int i = 0; i < box->getNumItems(); ++i)
                        if (box->getItemText (i).startsWith (item))
                        {
                            box->setSelectedItemIndex (i, juce::sendNotificationSync);
                            return true;
                        }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        ui::dialog::paintFrame (g, getLocalBounds().toFloat(), ui::dialog::Kind::window); // (round 190oo, WG-6)

        // section lines under the headers
        g.setColour (theme::colour::border);
        for (std::size_t c = 0; c < controls.size(); ++c)
            if (controls[c].kind == Control::header)
                g.fillRect (labels[c]->getBounds().removeFromBottom (1));
    }

    void resized() override
    {
        title.setBounds (ui::dialog::titleRow (getLocalBounds()));
        auto area = ui::dialog::bodyOf (getLocalBounds()).reduced (14, 10);
        info.setBounds (area.removeFromTop (36));
        area.removeFromTop (6);
        if (stripView != nullptr)
        {
            stripView->setBounds (area.removeFromTop (stripView->preferredHeight()));
            area.removeFromTop (6);
        }

        for (std::size_t c = 0; c < controls.size(); ++c)
        {
            if (controls[c].kind == Control::header)
            {
                labels[c]->setBounds (area.removeFromTop (headerHeight).withTrimmedTop (6));
                continue;
            }

            if (controls[c].joinPrevious)
                continue; // placed with the control before it

            if (controls[c].knob) // (round 190vq: FL's knobs, a row of them when the next ones join it)
            {
                auto row = area.removeFromTop (knobRowHeight).reduced (0, 3);
                std::size_t end = c + 1;
                while (end < controls.size() && controls[end].knob && controls[end].joinPrevious)
                    ++end;
                const auto rowLabel = row.removeFromLeft (labelColumn).withTrimmedLeft (controls[c].indent);
                if (end == c + 1)
                {
                    // (a knob alone, FL's Time mul: in the first column of the Levels row below, at the Levels knobs' size)
                    labels[c]->setBounds (rowLabel);
                    const auto size = row.getHeight() - 14;
                    editors[c]->setBounds (row.removeFromLeft (60).withSizeKeepingCentre (juce::jmin (60, size), size));
                    continue;
                }
                knobRowLabel.setBounds (rowLabel);
                const auto width = juce::jmin (60, row.getWidth() / (int) (end - c));
                for (auto k = c; k < end; ++k)
                {
                    auto cell = row.removeFromLeft (width);
                    // (the name may be wider than its knob: "MOD X" in a 40 px cell; it takes some of its neighbours' margins,
                    // never narrowed, #379)
                    labels[k]->setBounds (cell.removeFromBottom (14).expanded (juce::jmax (0, (64 - width) / 2), 0));
                    editors[k]->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), cell.getHeight()), cell.getHeight()));
                }
                continue;
            }

            auto row = area.removeFromTop (rowHeight).reduced (0, 3);
            labels[c]->setBounds (row.removeFromLeft (labelColumn).withTrimmedLeft (controls[c].indent));
            if (c + 1 < controls.size() && controls[c + 1].joinPrevious && editors[c] != nullptr && editors[c + 1] != nullptr)
            {
                // two editors on one row: a narrow first one (the key), the rest for the second (the list)
                editors[c]->setBounds (row.removeFromLeft (64));
                row.removeFromLeft (6);
                editors[c + 1]->setBounds (row);
                labels[c + 1]->setBounds ({});
                continue;
            }
            if (editors[c] != nullptr)
                editors[c]->setBounds (controls[c].kind == Control::toggle ? row.removeFromLeft (40) : row);
        }

        if (hasExtraButton())
            extraButton.setBounds (area.removeFromTop (rowHeight).reduced (0, 3).withTrimmedLeft (labelColumn).withWidth (160));

        auto buttons = area.removeFromBottom (30);
        acceptButton.setBounds (buttons.removeFromRight (100));
        buttons.removeFromRight (8);
        cancelButton.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        resetButton.setBounds (buttons.removeFromRight (90));
    }

private:
    static constexpr int rowHeight = 30, headerHeight = 26, knobRowHeight = 58;
    juce::Label knobRowLabel; // (round 190vq) the name of a row of knobs (FL's chopper: "Levels")
    // the title row (WG-6) is 21 px taller than the old 24 px title line under a 10 px margin
    static constexpr int titleGrowth = ui::dialog::titleRowHeight + 1 - 24;
    int labelColumn = 150; // (round 190oo WG-13: wider for long translations, see the constructor)

    bool hasExtraButton() const noexcept
    {
        // (round 190kd: the chord tool's Generate is FL's, in its strip's top bar)
        return tool == NoteTool::randomise || tool == NoteTool::humanize || tool == NoteTool::riffMachine;
    }

    // --- controls ------------------------------------------------------------------------------

    std::size_t add (Control c)
    {
        auto label = std::make_unique<juce::Label> (juce::String(), c.name);
        label->setFont (c.kind == Control::header ? theme::font (theme::type::small, true) : theme::font (theme::type::body));
        if (c.kind == Control::header)
            label->setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (*label);
        labels.push_back (std::move (label));

        std::unique_ptr<juce::Component> editor;
        const auto index = controls.size();
        const auto changed = [this, index] {
            if (! updating)
            {
                if (controls[index].onChange)
                    controls[index].onChange();
                preview();
            }
        };

        if (c.kind == Control::slider)
        {
            auto s = std::make_unique<PresetSlider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
            s->presets = c.presets;
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 78, 20);
            if (c.knob) // (round 190vq: FL's knob; the value shows while it turns and as its tooltip)
            {
                s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
                s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
                s->setPopupDisplayEnabled (true, true, this);
            }
            s->setRange (c.minimum, c.maximum, c.interval);
            s->setValue (c.initial, juce::dontSendNotification);
            s->setDoubleClickReturnValue (true, c.initial);
            if (c.format)
                s->textFromValueFunction = c.format;
            s->updateText();
            s->onValueChange = changed;
            editor = std::move (s);
        }
        else if (c.kind == Control::choice)
        {
            auto box = std::make_unique<juce::ComboBox>();
            if (c.fill)
                c.fill (*box);
            else
                box->addItemList (c.choices, 1);
            box->setSelectedItemIndex ((int) c.initial, juce::dontSendNotification);
            box->onChange = changed;
            editor = std::move (box);
        }
        else if (c.kind == Control::toggle)
        {
            auto toggle = std::make_unique<juce::ToggleButton>();
            toggle->setRadioGroupId (c.radioGroup);
            if (c.radioGroup != 0)
                toggle->getProperties().set ("lynxRadio", true); // drawn as a radio dot (Theme.cpp drawTickBox), as FL's
            toggle->setToggleState (c.initial > 0.5, juce::dontSendNotification);
            toggle->onClick = changed;
            editor = std::move (toggle);
        }
        else if (c.kind == Control::text)
        {
            auto edit = std::make_unique<juce::TextEditor>();
            edit->setText (c.initialText, false);
            edit->setFont (theme::font (theme::type::body));
            edit->onTextChange = changed;
            editor = std::move (edit);
        }

        if (editor != nullptr)
            addAndMakeVisible (*editor);
        editors.push_back (std::move (editor));
        controls.push_back (std::move (c));
        return index;
    }

    void header (const juce::String& name) { add ({ Control::header, name }); }

    double value (std::size_t i) const
    {
        if (auto* s = dynamic_cast<juce::Slider*> (editors[i].get()))
            return s->getValue();
        if (auto* b = dynamic_cast<juce::ComboBox*> (editors[i].get()))
            return juce::jmax (0, b->getSelectedItemIndex());
        if (auto* t = dynamic_cast<juce::ToggleButton*> (editors[i].get()))
            return t->getToggleState() ? 1.0 : 0.0;
        return 0.0;
    }

    int intValue (std::size_t i) const { return juce::roundToInt (value (i)); }
    bool on (std::size_t i) const { return value (i) > 0.5; }

    juce::String textValue (std::size_t i) const
    {
        if (auto* t = dynamic_cast<juce::TextEditor*> (editors[i].get()))
            return t->getText();
        return {};
    }

    void setValue (std::size_t i, double v)
    {
        const juce::ScopedValueSetter<bool> quiet (updating, true);

        if (auto* s = dynamic_cast<juce::Slider*> (editors[i].get()))
            s->setValue (v, juce::dontSendNotification);
        else if (auto* b = dynamic_cast<juce::ComboBox*> (editors[i].get()))
            b->setSelectedItemIndex ((int) v, juce::dontSendNotification);
        else if (auto* t = dynamic_cast<juce::ToggleButton*> (editors[i].get()))
            t->setToggleState (v > 0.5, juce::dontSendNotification);
    }

    void setText (std::size_t i, const juce::String& text)
    {
        const juce::ScopedValueSetter<bool> quiet (updating, true);
        if (auto* t = dynamic_cast<juce::TextEditor*> (editors[i].get()))
            t->setText (text, false);
    }

    void resetControls()
    {
        for (std::size_t i = 0; i < controls.size(); ++i)
        {
            if (controls[i].kind == Control::text)
                setText (i, controls[i].initialText);
            else if (controls[i].kind != Control::header)
                setValue (i, controls[i].initial);
        }

        seed = 1;
        preview();
    }

    // FL's Piano roll arpeggiator tool (round 190jv, coverage prtools-0003; core/FlArpeggiator.h): its pattern from the
    // user's FL install (Data/Patches/Scores/Arpeggiator, read only) and its options, after LYNX's own arpeggiator's
    // four. "None" keeps LYNX's arpeggiator; a pattern runs FL's law with FL's controls (DFM TPRArpForm, FL's defaults).
    static constexpr std::size_t flArpFirst = 4; // (the controls after Step, Gate, Direction, Octaves)
    void addFlArpeggiator()
    {
        header (tr ("FL arpeggiator pattern"));
        juce::StringArray patterns { tr ("None (the arpeggiator above)") };
        patterns.addArray (scoreFolder ("Arpeggiator").names);
        Control picker { Control::choice, tr ("Pattern"), 0, 0, 1, 0, {}, patterns };
        // FL's preset list (round 190kd, FL 2026 shot f23-arp-presets): the folder's own patterns first (FL: "Default"
        // at the top), then the patterns under a heading per folder ("1 note", "2 notes" … "Riff machine"), each by its
        // own name. The item id is the pattern's index + 2 (applyFlArpeggiator reads the id, the list's order is FL's)
        picker.fill = [] (juce::ComboBox& box) {
            box.addItem (tr ("None (the arpeggiator above)"), 1);
            const auto& names = scoreFolder ("Arpeggiator").names;
            for (int i = 0; i < names.size(); ++i)
                if (! names[i].containsChar ('/'))
                    box.addItem (names[i], i + 2);
            juce::String folder = "-";
            for (int i = 0; i < names.size(); ++i)
            {
                const auto& name = names[i];
                if (! name.containsChar ('/'))
                    continue;
                const auto here = name.upToLastOccurrenceOf ("/", false, false);
                if (here != folder)
                    box.addSectionHeading (here);
                folder = here;
                box.addItem (name.fromLastOccurrenceOf ("/", false, false), i + 2);
            }
        };
        add (std::move (picker));
        const juce::StringArray modes { tr ("Normal"), tr ("Flip"), tr ("Alternate") };
        add ({ Control::choice, tr ("Pattern mode"), 0, 2, 1, 0, {}, modes });
        add ({ Control::slider, tr ("Range (octaves)"), 1.0, 6.0, 1.0, 1.0, [] (double v) { return juce::String (juce::roundToInt (v)); } });
        add ({ Control::choice, tr ("Range mode"), 0, 2, 1, 0, {}, modes });
        add ({ Control::choice, tr ("Sync"), 0, 2, 1, 0, {}, { tr ("Time"), tr ("Block"), tr ("Chord") } });
        add ({ Control::slider, tr ("Time mul"), 1.0, 7.0, 1.0, 4.0, [] (double v) {
                  static const char* names[] = { "1/8", "1/4", "1/2", "1", "2", "3", "4" };
                  return juce::String::charToString ((juce::juce_wchar) 0x00D7) + names[juce::jlimit (1, 7, juce::roundToInt (v)) - 1];
              } });
        add ({ Control::slider, tr ("Gate"), 0.0, 48.0, 1.0, 48.0, [] (double v) { return juce::String (juce::roundToInt (v * 100.0 / 48.0)) + "%"; } });
        add ({ Control::toggle, tr ("Group notes"), 0, 1, 1, 0 });
        addLevelStrengths();
    }

    bool applyFlArpeggiator (Pattern& p)
    {
        const auto first = flArpFirst + 1; // (after the header)
        const auto* box = getCombo (first);
        const auto pattern = (box != nullptr ? box->getSelectedId() : 1) - 2; // (the id: the list is in FL's order)
        if (pattern < 0)
            return false;
        const auto score = scoreFolder ("Arpeggiator").load (pattern);
        if (! score)
        {
            status = tr ("The pattern could not be read. Choose another file.");
            return true;
        }
        flarp::Options f;
        f.patternMode = (flarp::Mode) juce::jlimit (0, 2, intValue (first + 1));
        f.range = juce::jlimit (1, 6, intValue (first + 2));
        f.rangeMode = (flarp::Mode) juce::jlimit (0, 2, intValue (first + 3));
        f.sync = (flarp::Sync) juce::jlimit (0, 2, intValue (first + 4));
        f.timeMul = juce::jlimit (1, 7, intValue (first + 5));
        f.gate = juce::jlimit (0, 48, intValue (first + 6));
        f.groupNotes = on (first + 7);
        const auto s = levelStrengths (first + 9); // (after the strengths' header)
        const auto wheel = [] (float v) { return juce::jlimit (0, 128, juce::roundToInt (v * 128.0f)); };
        f.strength = { wheel (s.pan), wheel (s.velocity), wheel (s.release), wheel (s.modX), wheel (s.modY), wheel (s.pitch) };
        flarp::apply (p, indices, flarp::prepare (*score, f), f);
        return true;
    }

    juce::StringArray levelNames() const
    {
        juce::StringArray levels;
        for (int l = 0; l < notetools::levelCount; ++l)
            levels.add (tr (notetools::levelName ((notetools::Level) l)));
        return levels;
    }

    // adds the six level-strength sliders (FL's PAN VEL MOD X REL MOD Y PITCH wheels); returns the first index
    std::size_t addLevelStrengths()
    {
        header (tr ("Level strengths"));
        const auto first = add ({ Control::slider, tr ("Velocity"), 0.0, 1.0, 0.01, 1.0, percent });
        add ({ Control::slider, tr ("Pan"), 0.0, 1.0, 0.01, 1.0, percent });
        add ({ Control::slider, tr ("Release"), 0.0, 1.0, 0.01, 1.0, percent });
        add ({ Control::slider, tr ("Mod X"), 0.0, 1.0, 0.01, 1.0, percent });
        add ({ Control::slider, tr ("Mod Y"), 0.0, 1.0, 0.01, 1.0, percent });
        add ({ Control::slider, tr ("Fine pitch"), 0.0, 1.0, 0.01, 1.0, percent });
        return first;
    }

    // FL's chopper's Levels row (round 190vq, issue #411): six knobs in FL's order, 100 % by default
    std::size_t addLevelKnobs()
    {
        knobRowLabel.setText (tr ("Levels"), juce::dontSendNotification);
        knobRowLabel.setFont (theme::font (theme::type::body));
        addAndMakeVisible (knobRowLabel);
        std::size_t first = 0;
        // FL draws each Levels knob's ring in its level's colour (purple, blue, green, lime, yellow, red)
        static constexpr std::uint32_t rings[] { 0xff8a6cf0, 0xff4aa8e8, 0xff3cc88c, 0xff8cd23c, 0xffe8c23c, 0xffe85454 };
        int ring = 0;
        for (const auto* name : { "Pan", "Vel", "Rel", "Mod X", "Mod Y", "Pitch" })
        {
            Control k { Control::slider, tr (name).toUpperCase(), 0.0, 1.0, 0.01, 1.0, percent };
            k.knob = true;
            k.joinPrevious = std::string_view (name) != "Pan";
            const auto at = add (k);
            if (auto* knob = dynamic_cast<juce::Slider*> (editors[at].get()))
                knob->setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (rings[ring]));
            ++ring;
            labels[at]->setFont (theme::font (theme::type::small));
            labels[at]->setJustificationType (juce::Justification::centred);
            if (! k.joinPrevious)
                first = at;
        }
        return first;
    }

    prtools::LevelStrengths levelKnobStrengths (std::size_t first) const
    {
        prtools::LevelStrengths s;
        s.pan = (float) value (first);
        s.velocity = (float) value (first + 1);
        s.release = (float) value (first + 2);
        s.modX = (float) value (first + 3);
        s.modY = (float) value (first + 4);
        s.pitch = (float) value (first + 5);
        return s;
    }

    prtools::LevelStrengths levelStrengths (std::size_t first) const
    {
        prtools::LevelStrengths s;
        s.velocity = (float) value (first);
        s.pan = (float) value (first + 1);
        s.release = (float) value (first + 2);
        s.modX = (float) value (first + 3);
        s.modY = (float) value (first + 4);
        s.pitch = (float) value (first + 5);
        return s;
    }

    juce::StringArray withBuiltIn (const juce::String& builtIn, const juce::StringArray& files) const
    {
        juce::StringArray list { builtIn };
        list.addArray (files);
        return list;
    }

    void buildControls()
    {
        const auto steps = [] (double v) { return juce::String (v, 2) + " " + tr ("steps"); };

        switch (tool)
        {
            case NoteTool::strum:
                add ({ Control::slider, tr ("Spread"), 0.0, 2.0, 0.01, 0.25, steps });
                add ({ Control::slider, tr ("Curve"), -1.0, 1.0, 0.01, 0.0, [] (double v) { return juce::String (v, 2); } });
                add ({ Control::slider, tr ("Velocity per note"), -0.25, 0.25, 0.01, 0.0, signedPercent });
                add ({ Control::choice, tr ("Direction"), 0, 1, 1, 0, {}, { tr ("Low to high"), tr ("High to low") } });
                add ({ Control::toggle, tr ("Alternate"), 0, 1, 1, 0 });
                add ({ Control::toggle, tr ("Keep the ends"), 0, 1, 1, 1 });
                break;
            case NoteTool::arpeggiate:
                add ({ Control::choice, tr ("Step"), 0, 5, 1, 3, {}, { "1/4", "1/8", tr ("1/8 triplet"), "1/16", tr ("1/16 triplet"), "1/32" } });
                add ({ Control::slider, tr ("Gate"), 0.05, 1.0, 0.01, 0.8, percent });
                add ({ Control::choice, tr ("Direction"), 0, 3, 1, 0, {}, { tr ("Up"), tr ("Down"), tr ("Up and down"), tr ("Down and up") } });
                add ({ Control::slider, tr ("Octaves"), 1.0, 4.0, 1.0, 1.0, [] (double v) { return juce::String (juce::roundToInt (v)); } });
                addFlArpeggiator();
                break;
            case NoteTool::flip:
            {
                // FL's score flipper (live check 190cq, shot curves190bw-04): two exclusive radios, "Preserve start times"
                // under the horizontal one and on at the first open
                Control horizontal { Control::toggle, tr ("Flip horizontally"), 0, 1, 1, 1 };
                horizontal.radioGroup = 1;
                add (horizontal);
                Control preserve { Control::toggle, tr ("Preserve start times"), 0, 1, 1, 1 };
                preserve.indent = 24;
                add (preserve);
                Control vertical { Control::toggle, tr ("Flip vertically"), 0, 1, 1, 0 };
                vertical.radioGroup = 1;
                add (vertical);
                break;
            }
            case NoteTool::randomise:
                add ({ Control::slider, tr ("Velocity"), 0.0, 1.0, 0.01, 0.2, percent });
                add ({ Control::slider, tr ("Pan"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::slider, tr ("Fine pitch"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::slider, tr ("Timing"), 0.0, 0.5, 0.01, 0.0, steps });
                add ({ Control::slider, tr ("Length"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::toggle, tr ("Both directions"), 0, 1, 1, 1 });
                // FL's randomizer also has strengths for Mod X, Mod Y and Release (round 190bw)
                add ({ Control::slider, tr ("Mod X"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::slider, tr ("Mod Y"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::slider, tr ("Release"), 0.0, 1.0, 0.01, 0.0, percent });
                break;
            case NoteTool::scaleLevels:
                add ({ Control::choice, tr ("Level"), 0, (double) notetools::levelCount - 1, 1, 0, {}, levelNames() });
                add ({ Control::slider, tr ("Scale at the start"), -2.0, 2.0, 0.01, 1.0, percent }); // FL's Multiply: -200 % ... 200 %
                add ({ Control::slider, tr ("Scale at the end"), -2.0, 2.0, 0.01, 1.0, percent });
                add ({ Control::slider, tr ("Offset"), -1.0, 1.0, 0.01, 0.0, signedPercent });
                // FL's level scaling: Center (the value the scaling turns around) and Tension (bends the distance
                // from the centre). FL's Center starts at 0 for every level; LYNX starts it on the centre line for
                // pan and fine pitch, which is how this tool always scaled them.
                add ({ Control::slider, tr ("Center"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::slider, tr ("Tension"), -1.0, 1.0, 0.01, 0.0, signedPercent });
                controls[0].onChange = [this] {
                    setValue (4, notetools::levelIsBipolar ((notetools::Level) intValue (0)) ? 0.5 : 0.0);
                };
                break;
            case NoteTool::limit:
                add ({ Control::slider, tr ("Lowest note"), 0.0, 127.0, 1.0, 36.0, [] (double v) { return keyName (juce::roundToInt (v)); } });
                add ({ Control::slider, tr ("Highest note"), 0.0, 127.0, 1.0, 84.0, [] (double v) { return keyName (juce::roundToInt (v)); } });
                add ({ Control::slider, tr ("Lowest velocity"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::slider, tr ("Highest velocity"), 0.0, 1.0, 0.01, 1.0, percent });
                // FL's limiter / transposer: "Key / scale restriction" (base key, scale, Snap) and "Keyboard range /
                // transpose" (Wrap to top / bottom, the transposition FL sets with the keyboard's marked key)
                add ({ Control::header, tr ("Key / scale restriction") });
                add ({ Control::choice, tr ("Key / scale"), 0, 11, 1, 0, {}, pitchClassNames() });
                {
                    // FL's list (System/Config/Chords.map; live check 190cq, shot curves190bw-05f): (none), the chords
                    // in groups under "Chords", then the scales under "Scales"; key and list share FL's one row
                    const auto& list = notetools::limitRestrictions();
                    Control restriction { Control::choice, {}, 0, (double) list.size() - 1, 1, 0 };
                    restriction.joinPrevious = true;
                    restriction.fill = [] (juce::ComboBox& box) {
                        const auto& entries = notetools::limitRestrictions();
                        for (std::size_t i = 0; i < entries.size(); ++i)
                        {
                            const auto& e = entries[i];
                            if (e.groupStart && e.kind == notetools::LimitRestriction::chord && (i == 1 || entries[i - 1].kind != e.kind))
                                box.addSectionHeading (tr ("Chords"));
                            else if (e.groupStart && e.kind == notetools::LimitRestriction::scale)
                                box.addSectionHeading (tr ("Scales"));
                            else if (e.groupStart)
                                box.addSeparator();
                            box.addItem (e.kind == notetools::LimitRestriction::chord ? juce::String (e.name) : tr (e.name), (int) i + 1);
                        }
                    };
                    add (restriction);
                }
                add ({ Control::choice, tr ("Snap"), 0, 2, 1, 0, {}, { tr ("Above"), tr ("Under"), tr ("Alternate") } });
                add ({ Control::header, tr ("Keyboard range / transpose") });
                add ({ Control::toggle, tr ("Wrap to top / bottom"), 0, 1, 1, 0 });
                add ({ Control::slider, tr ("Transpose"), -48.0, 48.0, 1.0, 0.0, [] (double v) {
                    const auto n = juce::roundToInt (v);
                    return (n > 0 ? "+" : "") + juce::String (n);
                } });
                break;

            case NoteTool::quantize:
            {
                // FL's quantizer: start/duration strength 64/128, sensitivity 36 (REA_rodada83 §1)
                add ({ Control::choice, tr ("Template"), 0, 0, 1, 0, {}, withBuiltIn (tr ("Piano roll grid"), scoreFolder ("Quantization").names) });
                add ({ Control::slider, tr ("Grid swing"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::slider, tr ("Start time"), 0.0, 1.0, 1.0 / 128.0, 0.5, percent });
                add ({ Control::choice, tr ("Duration"), 0, 3, 1, 0, {},
                       { tr ("Leave duration"), tr ("Leave end time"), tr ("Quantize duration"), tr ("Quantize end time") } });
                add ({ Control::slider, tr ("Duration strength"), 0.0, 1.0, 1.0 / 128.0, 0.5, percent });
                add ({ Control::slider, tr ("Sensitivity"), 12.0, 192.0, 1.0, 36.0, [] (double v) { return stepsText (v / 48.0); } });
                levelsAt = addLevelStrengths();
                break;
            }
            case NoteTool::chop:
            {
                // FL's chopper (TPRSliceForm, REA_rodada83 §2; round 190vq, issue #411): FL's names, its "Default" pattern
                // (Chopping\Default.fsc of the user's FL, four 1/16 notes a beat) chosen at the start and by Reset when it is
                // there, Time mul x1, Absolute pattern on, Group notes off, the levels at 100 %
                const auto& chopping = scoreFolder ("Chopping");
                const auto flDefault = chopping.names.indexOf ("Default");
                add ({ Control::choice, tr ("Pattern"), 0, 0, 1, flDefault >= 0 ? (double) (flDefault + 1) : 0.0, {}, withBuiltIn (tr ("Piano roll grid"), chopping.names) });
                // FL's window (TPRSliceForm, issue #411's shot): the Time mul knob (7 places), the Levels knobs in one row (PAN,
                // VEL, REL, MOD X, MOD Y, PITCH, 100 %), then the two switches
                header (tr ("Options")); // (FL's "Options" fold under the pattern row)
                Control timeMul { Control::slider, tr ("Time mul"), 1.0, 7.0, 1.0, 4.0, [] (double v) {
                    static const char* names[] { "x1/8", "x1/4", "x1/2", "x1", "x2", "x3", "x4" };
                    return juce::String (names[juce::jlimit (1, 7, juce::roundToInt (v)) - 1]);
                } };
                timeMul.knob = true;
                const auto timeMulAt = add (timeMul);
                if (auto* knob = dynamic_cast<juce::Slider*> (editors[timeMulAt].get()))
                    knob->setColour (juce::Slider::rotarySliderFillColourId, theme::colour::accent); // (FL: its one coloured mark)
                levelsAt = addLevelKnobs();
                add ({ Control::toggle, tr ("Absolute pattern"), 0, 1, 1, 1 });
                add ({ Control::toggle, tr ("Group notes"), 0, 1, 1, 0 });
                break;
            }
            case NoteTool::flam:
            {
                const auto preset = add ({ Control::choice, tr ("Preset"), 0, 4, 1, 3, {},
                                           { tr ("Custom"), tr ("Flam"), tr ("Early flam"), tr ("Double stroke"), tr ("Early double stroke") } });
                controls[preset].onChange = [this, preset] {
                    const auto p = intValue (preset);
                    if (p == 0)
                        return;
                    const auto o = prtools::flamPreset ((prtools::FlamPreset) (p - 1));
                    setValue (1, o.time);
                    setValue (2, o.velocity / 128.0);
                    setValue (3, o.absolute ? 1 : 0);
                    setValue (4, o.before ? 1 : 0);
                    if (auto* s = dynamic_cast<juce::Slider*> (editors[1].get()))
                        s->updateText();
                };
                add ({ Control::slider, tr ("Time"), -192.0, 192.0, 1.0, 192.0, [this] (double v) {
                           return controls.size() > 3 && on (3) ? juce::String (v * 100.0 / 192.0, 1) + " ms" : stepsText (v / 192.0);
                       } });
                add ({ Control::slider, tr ("Velocity"), 0.0, 1.0, 1.0 / 128.0, 85.0 / 128.0, percent });
                add ({ Control::toggle, tr ("Time in milliseconds"), 0, 1, 1, 0 });
                add ({ Control::toggle, tr ("Before the note"), 0, 1, 1, 0 });
                for (std::size_t c = 1; c <= 4; ++c)
                    controls[c].onChange = [this] {
                        setValue (0, 0);
                        if (auto* s = dynamic_cast<juce::Slider*> (editors[1].get()))
                            s->updateText();
                    };
                break;
            }
            case NoteTool::lfo:
            {
                // FL's speed wheel, shown as the period (right = longer)
                const auto speed = [] (double v) { return stepsText (prtools::lfoPeriod (40960 - juce::roundToInt (v)) / ticksPerStep); };
                add ({ Control::choice, tr ("Level"), 0, (double) notetools::levelCount - 1, 1, 0, {}, levelNames() });
                add ({ Control::choice, tr ("Shape"), 0, 2, 1, 0, {}, { tr ("Sine"), tr ("Triangle"), tr ("Square") } });
                add ({ Control::slider, tr ("Phase"), 0.0, 1.0, 0.01, 0.5, percent });
                header (tr ("Start"));
                add ({ Control::slider, tr ("Value"), 0.0, 1.0, 0.01, 0.5, percent });
                add ({ Control::slider, tr ("Range"), -1.0, 1.0, 0.01, 0.25, signedPercent });
                // FL's SpeedWheelMenu on both speed wheels [RES FLEngine TPRLFOForm: "1 step" … "512 steps", tags 9 … 0;
                // DECOMP 0xde93e0: wheel = tag × maximum / 10 = tag × 4096, a period of 2^(9 − tag) steps]
                Control period { Control::slider, tr ("Period"), 0.0, 40960.0, 1.0, 20480.0, speed };
                for (int tag = 9; tag >= 0; --tag)
                    period.presets.push_back ({ tag == 9 ? tr ("1 step") : tr ("{0} steps", { juce::String (1 << (9 - tag)) }), 40960.0 - 4096.0 * tag });
                add (period);
                header (tr ("End"));
                add ({ Control::toggle, tr ("Change toward the end"), 0, 1, 1, 0 });
                add ({ Control::slider, tr ("Value"), 0.0, 1.0, 0.01, 0.5, percent });
                add ({ Control::slider, tr ("Range"), -1.0, 1.0, 0.01, 0.25, signedPercent });
                add (period);
                add ({ Control::toggle, tr ("Logarithmic speed change"), 0, 1, 1, 0 });
                break;
            }
            case NoteTool::claw:
            {
                juce::StringArray trash;
                for (auto* n : prtools::clawTrashNames())
                    trash.add (juce::String (n) == "(none)" ? tr ("(none)") : juce::String (n));
                add ({ Control::choice, tr ("Period"), 0, 4, 1, 0, {}, { tr ("1 beat"), tr ("2 beats"), tr ("4 beats"), tr ("8 beats"), tr ("16 beats") } });
                add ({ Control::choice, tr ("Remove every"), 0, 9, 1, 3, {}, trash });
                add ({ Control::slider, tr ("Time distortion"), -1.0, 1.0, 1.0 / 1024.0, 0.0, signedPercent });
                add ({ Control::toggle, tr ("Stretch to compensate"), 0, 1, 1, 1 });
                add ({ Control::toggle, tr ("Remove short notes"), 0, 1, 1, 1 });
                break;
            }
            case NoteTool::articulate:
            {
                const auto preset = add ({ Control::choice, tr ("Preset"), 0, 5, 1, 1, {},
                                           { tr ("Custom"), tr ("Legato"), tr ("Portato"), tr ("Staccato"), tr ("Small gaps"), tr ("Only chop chords") } });
                controls[preset].onChange = [this, preset] {
                    const auto p = intValue (preset);
                    if (p == 0)
                        return;
                    const auto o = prtools::articulatePreset ((prtools::ArticulatePreset) (p - 1));
                    setValue (1, o.multiply / 100.0);
                    setValue (2, o.variation / 100.0);
                    setValue (3, o.gap);
                    setValue (5, o.useLengths ? 1 : 0);
                    setValue (6, o.chopChords ? 1 : 0);
                };
                add ({ Control::slider, tr ("Length"), 0.1, 1.0, 0.01, 1.0, percent });
                add ({ Control::slider, tr ("Variation"), 0.0, 1.0, 0.01, 0.0, percent });
                add ({ Control::slider, tr ("Gap"), 0.0, 240.0, 1.0, 0.0, [] (double v) { return stepsText (v / 240.0); } });
                add ({ Control::slider, tr ("Variation seed"), 0.0, 999.0, 1.0, 0.0, [] (double v) { return juce::String (juce::roundToInt (v)); } });
                add ({ Control::toggle, tr ("Scale the notes' own lengths"), 0, 1, 1, 0 });
                add ({ Control::toggle, tr ("Chop chords"), 0, 1, 1, 0 });
                for (std::size_t c = 1; c <= 6; ++c)
                    controls[c].onChange = [this] { setValue (0, 0); };
                break;
            }
            case NoteTool::riffMachine:
            {
                juce::StringArray prog, chord;
                for (int v = 0; v < prtools::builtInRiffProgressionCount(); ++v)
                    prog.add (tr ("Built-in") + " " + juce::String (v + 1) + ": " + tr (prtools::builtInRiffProgression (v).name));
                prog.addArray (scoreFolder ("Chopping/Riff machine step 1").names);
                for (int v = 0; v < prtools::builtInRiffChordCount(); ++v)
                    chord.add (tr ("Built-in") + " " + juce::String (v + 1) + ": " + tr (prtools::builtInRiffChord (v).name));
                chord.addArray (scoreFolder ("Chopping/Riff machine step 2").names);

                add ({ Control::slider, tr ("Length"), 1.0, 16.0, 1.0, 4.0, [] (double v) { return juce::String (juce::roundToInt (v)) + " " + tr ("bars"); } });
                add ({ Control::toggle, tr ("Work on the existing notes"), 0, 1, 1, 0 });
                header (tr ("Steps"));
                add ({ Control::toggle, tr ("1. Progression"), 0, 1, 1, 1 });
                add ({ Control::choice, tr ("Rhythm and melody"), 0, 0, 1, 0, {}, prog });
                add ({ Control::toggle, tr ("2. Chords"), 0, 1, 1, 1 });
                add ({ Control::choice, tr ("Chord shape"), 0, 0, 1, 0, {}, chord });
                add ({ Control::toggle, tr ("3. Arpeggio"), 0, 1, 1, 0 });
                add ({ Control::toggle, tr ("4. Mirror"), 0, 1, 1, 0 });          // (round 190vt: FL's order, Mirror before Levels)
                add ({ Control::toggle, tr ("5. Humanize levels"), 0, 1, 1, 0 });
                add ({ Control::toggle, tr ("6. Articulation"), 0, 1, 1, 1 });
                add ({ Control::toggle, tr ("7. Groove"), 0, 1, 1, 0 });
                add ({ Control::toggle, tr ("8. Fit to the scale"), 0, 1, 1, 1 });
                add ({ Control::choice, tr ("Key"), 0, 11, 1, 0, {}, pitchClassNames() });
                juce::StringArray scaleNames;
                for (std::size_t s = 1; s < notetools::scales().size(); ++s)
                    scaleNames.add (tr (notetools::scales()[s].name));
                add ({ Control::choice, tr ("Scale"), 0, 0, 1, 0, {}, scaleNames });
                // round 190vt (QW-F14): FL's step captions ("Step 4. Flips / mirrors"...) and its option's hint, as the
                // rows' hints
                const std::pair<std::size_t, const char*> captions[] { { 1, TR_NOOP ("Work as effect on the existing score") },
                                                                       { 3, TR_NOOP ("Creates the progression") },
                                                                       { 5, TR_NOOP ("Turns into chord progression") },
                                                                       { 7, TR_NOOP ("Adds arpeggiation") },
                                                                       { 8, TR_NOOP ("Flips / mirrors") },
                                                                       { 9, TR_NOOP ("Humanizes note levels") },
                                                                       { 10, TR_NOOP ("Interprets performance") },
                                                                       { 11, TR_NOOP ("Adds groove") },
                                                                       { 12, TR_NOOP ("Restricts & transposes") } };
                for (const auto& [row, text] : captions)
                {
                    labels[row]->setTooltip (tr (text));
                    if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (editors[row].get()))
                        t->setTooltip (tr (text));
                }
                break;
            }
            case NoteTool::euclidean:
            {
                const auto count = [] (double v) { return juce::String (juce::roundToInt (v)); };
                add ({ Control::slider, tr ("Steps"), 1.0, 32.0, 1.0, 16.0, count });
                add ({ Control::slider, tr ("Pulses"), 0.0, 32.0, 1.0, 5.0, count });
                add ({ Control::slider, tr ("Rotation"), 0.0, 31.0, 1.0, 0.0, count });
                add ({ Control::choice, tr ("Step"), 0, 3, 1, 2, {}, { "1/4", "1/8", "1/16", "1/32" } });
                add ({ Control::slider, tr ("Length"), 1.0, 16.0, 1.0, 1.0, [] (double v) { return juce::String (juce::roundToInt (v)) + " " + tr ("bars"); } });
                add ({ Control::slider, tr ("Key"), 0.0, 127.0, 1.0, 60.0, [] (double v) { return keyName (juce::roundToInt (v)); } });
                add ({ Control::slider, tr ("Velocity"), 0.0, 1.0, 0.01, 0.78, percent });
                add ({ Control::slider, tr ("Gate"), 0.05, 1.0, 0.01, 0.5, percent });
                add ({ Control::slider, tr ("Accent on the first hit"), 0.0, 0.5, 0.01, 0.0, signedPercent });
                if (! indices.empty() && indices.front() >= 0 && indices.front() < (int) originals.size())
                    setValue (5, originals[(std::size_t) indices.front()].key); // the rhythm on the key that was there
                break;
            }
            case NoteTool::humanize:
                add ({ Control::slider, tr ("Timing"), 0.0, 60.0, 1.0, 12.0, [] (double v) { return stepsText (v / ticksPerStep); } });
                add ({ Control::slider, tr ("Velocity"), 0.0, 0.5, 0.01, 0.08, percent });
                add ({ Control::slider, tr ("Length"), 0.0, 0.5, 0.01, 0.05, percent });
                add ({ Control::toggle, tr ("Softer off-beat notes"), 0, 1, 1, 1 });
                break;
            case NoteTool::noteRepeat:
                add ({ Control::choice, tr ("Rate"), 0, 5, 1, 3, {}, { "1/4", "1/8", tr ("1/8 triplet"), "1/16", tr ("1/16 triplet"), "1/32" } });
                add ({ Control::slider, tr ("Gate"), 0.05, 1.0, 0.01, 0.5, percent });
                add ({ Control::slider, tr ("Velocity per repeat"), 0.5, 1.2, 0.01, 0.9, percent });
                add ({ Control::slider, tr ("Pitch per repeat"), -12.0, 12.0, 1.0, 0.0, [] (double v) {
                           const auto st = juce::roundToInt (v);
                           return (st > 0 ? "+" : "") + juce::String (st) + " " + tr ("semitones");
                       } });
                break;
            case NoteTool::chordProgression:
            {
                juce::StringArray presets { tr ("(typed or generated)") };
                for (const auto& p : progressionPresets())
                    presets.add (lynx::utf8text::toJuce (p.name) + (p.minor ? " (" + tr ("minor") + ")" : juce::String()));
                juce::StringArray rhythms { tr ("Held chords") };
                for (const auto& r : rhythmPresets())
                    rhythms.add (lynx::utf8text::toJuce (r.name));

                const auto first = progressionPresets().empty() ? std::string ("I-V-vi-IV") : progressionPresets().front().numerals;
                add ({ Control::choice, tr ("Key"), 0, 11, 1, 0, {}, pitchClassNames() });
                add ({ Control::choice, tr ("Scale"), 0, 1, 1, 0, {}, { tr ("Major"), tr ("Minor") } });
                const auto preset = add ({ Control::choice, tr ("Preset"), 0, 0, 1, 1, {}, presets });
                add ({ Control::text, tr ("Progression"), 0, 0, 0, 0, {}, {}, lynx::utf8text::toJuce (first) });
                controls[preset].onChange = [this, preset] {
                    const auto p = intValue (preset) - 1;
                    if (p < 0 || p >= (int) progressionPresets().size())
                        return;
                    const auto& pr = progressionPresets()[(std::size_t) p];
                    setValue (1, pr.minor ? 1 : 0);
                    setText (3, lynx::utf8text::toJuce (pr.numerals));
                };
                controls[3].onChange = [this] { setValue (2, 0); };
                add ({ Control::slider, tr ("Chords to generate"), 2.0, 16.0, 1.0, 4.0, [] (double v) { return juce::String (juce::roundToInt (v)); } });
                add ({ Control::slider, tr ("Adventurous"), 0.0, 1.0, 0.01, 0.3, percent });
                add ({ Control::choice, tr ("Chord length"), 0, 3, 1, 2, {}, { tr ("1 beat"), tr ("2 beats"), tr ("1 bar"), tr ("2 bars") } });
                add ({ Control::slider, tr ("Octave"), 2.0, 7.0, 1.0, 4.0, [] (double v) { return "C" + juce::String (juce::roundToInt (v)); } });
                add ({ Control::choice, tr ("Rhythm"), 0, 0, 1, 0, {}, rhythms });
                add ({ Control::toggle, tr ("Bass note"), 0, 1, 1, 1 });
                add ({ Control::toggle, tr ("Smooth voicing"), 0, 1, 1, 0 }); // (round 190zk-C: off = FL's render law, FL-exact)
                // FL's MidiLearnCheckBox (round 190kd, coverage prtools-0117): the selected chord is replaced by the next
                // chord played on a MIDI controller (or the typing keyboard)
                add ({ Control::toggle, tr ("Learn from MIDI input"), 0, 1, 1, 0 });
                {
                    // (FL keeps it in the learn button's menu, off by default)
                    Control next { Control::toggle, tr ("Auto learn next chord"), 0, 1, 1, 0 };
                    next.indent = 16;
                    add (std::move (next));
                }
                // FL's OneNotePreviewCheckBox (round 190zk-C): "Play notes from C5 to preview chords"
                add ({ Control::toggle, tr ("One note preview"), 0, 1, 1, 0 });
                // FL's Advanced tab (round 190zk-C, REA chordtool2-spec §3): the knobs LYNX's generator honours, FL's names
                add ({ Control::slider, tr ("Chord repeats"), 0.0, 1.0, 0.01, 0.5, percent });                                // 14
                add ({ Control::slider, tr ("Extensions: frequency"), 0.0, 1.0, 0.01, 0.5, percent });                        // 15
                add ({ Control::slider, tr ("Looping bias"), 0.0, 1.0, 0.01, 0.0, percent });                                 // 16
                add ({ Control::choice, tr ("Extensions: max per chord"), 0, 1, 1, 1, {}, { "1", "2" } });                   // 17
                add ({ Control::choice, tr ("Lengths per loop"), 0, 3, 1, 2, {}, { "1", "2", "4", "8" } });                 // 18
                add ({ Control::toggle, tr ("Fix generate seed"), 0, 1, 1, 0 });                                            // 19
                // the strip follows the options (FL: Key tab, Count, Length with Rescale, Octave with Transpose)
                controls[0].onChange = [this] { applyKeyFromControls(); };
                controls[1].onChange = [this] { applyKeyFromControls(); };
                {
                    auto presetChange = controls[preset].onChange;
                    controls[preset].onChange = [this, presetChange] {
                        if (presetChange)
                            presetChange();
                        stripFromText();
                    };
                }
                controls[3].onChange = [this] {
                    setValue (2, 0);
                    stripFromText();
                };
                controls[4].onChange = [this] {
                    chordstrip::setCount (chordState.strip, intValue (4), chordLength(), chordGenOptions());
                    syncChordText();
                    if (stripView != nullptr)
                        stripView->remember(); // (round 190zk-C)
                };
                controls[5].onChange = [this] { chordState.adventure = (float) value (5); };
                controls[6].onChange = [this] {
                    for (auto& b : chordState.strip.blocks)
                        b.length = chordLength();
                };
                controls[7].onChange = [this] {
                    chordState.octave = intValue (7);
                    chordstrip::voiceLead (chordState.strip, chordState.octave, chordState.smooth);
                };
                controls[10].onChange = [this] {
                    chordState.smooth = on (10);
                    chordstrip::voiceLead (chordState.strip, chordState.octave, chordState.smooth, true);
                };
                controls[11].onChange = [this] {
                    if (stripView != nullptr && stripView->setLearning (on (11)) != on (11))
                        setValue (11, 0);
                };
                controls[12].onChange = [this] { chordState.autoLearnNext = on (12); };
                controls[13].onChange = [this] {
                    if (stripView != nullptr)
                        stripView->setOneNotePreview (on (13));
                };
                for (int k = 14; k <= 19; ++k)
                    controls[(std::size_t) k].onChange = [this] { readAdvanced(); };
                break;
            }
        }
    }

    // --- FL's chord tool (round 190kd) -------------------------------------------------------------

    std::int64_t chordLength() const
    {
        static const std::int64_t lengths[] = { 1, 2, 4, 8 };
        const auto l = juce::jlimit (0, 3, intValue (6));
        return l < 2 ? (std::int64_t) ppq * lengths[l] : meter.bar() * (l == 2 ? 1 : 2);
    }

    // (round 190zk-C) FL's Advanced knobs from the dialog's rows
    void readAdvanced()
    {
        static const int loops[] = { 1, 2, 4, 8 };
        auto& a = chordState.advanced;
        a.repeats = (float) value (14);
        a.extensions = (float) value (15);
        a.loopBias = (float) value (16);
        a.maxExtensions = juce::jlimit (0, 1, intValue (17)) + 1;
        a.loopLength = loops[juce::jlimit (0, 3, intValue (18))];
        a.fixSeed = on (19);
    }

    chordstrip::GenerateOptions chordGenOptions() const
    {
        chordstrip::GenerateOptions o;
        o.advanced = chordState.advanced;
        o.mode = chordState.mode;
        o.adventure = chordState.adventure;
        o.seed = chordState.seed;
        o.octave = chordState.octave;
        o.smoothVoicing = chordState.smooth;
        o.accompany = chordState.nonChord != chordstrip::NonChord::replaceAll;
        return o;
    }

    void initChordTool()
    {
        chordState.octave = intValue (7);
        chordState.adventure = (float) value (5);
        chordState.smooth = on (10);

        // the notes the tool found (the selection, or the channel's notes): Analyze reads them, from the progression's start
        const auto start = generatorStart();
        for (auto i : indices)
            if (i >= 0 && i < (int) originals.size())
            {
                auto n = originals[(std::size_t) i];
                n.start -= start;
                existingNotes.push_back (n);
            }
        chordState.analyzeAvailable = ! existingNotes.empty();
        chordState.opening = existingNotes;

        // with notes, the key is guessed from them (FL opens on the key it analyses; LYNX: its Automatic guess,
        // core/ScaleDetect.h, the minor read as the natural minor)
        if (const auto key = chordstrip::guessKey (existingNotes))
        {
            setValue (0, key->tonic);
            setValue (1, key->minor ? 1 : 0);
        }

        // FL opens on a progression of its own: the blocks of the first preset's length and count, then Generate
        // (Rework, following the notes found)
        stripFromText();
        chordstrip::generate (chordState.strip, existingNotes, chordGenOptions());
        setText (3, lynx::utf8text::toJuce (chordstrip::toText (chordState.strip)));
        setValue (2, 0);

        stripView = std::make_unique<ChordStripView> (engine, chordState, channel);
        stripView->onChanged = [this] {
            syncChordText();
            preview();
        };
        stripView->onGenerate = [this] { generateChords(); };
        stripView->onKeyChanged = [this] {
            setValue (0, chordState.strip.tonic);
            setValue (1, chordState.strip.minor ? 1 : 0);
        };
        stripView->bassOn = [this] { return on (9); };
        stripView->setBassOn = [this] (bool yes) { setValue (9, yes ? 1 : 0); };
        stripView->onLearnToggled = [this] (bool yes) { setValue (11, yes ? 1 : 0); };
        stripView->onMessage = [this] (const juce::String& text) {
            status = text;
            updateInfo();
            status.clear();
        };
        stripView->onSnapExisting = [this] (int block) {
            chordState.snapBlocks.insert (block);
            preview();
        };
        stripView->onUndo = [this] { // (round 190zk-C: the strip's own undo / redo put a progression back)
            syncChordText();
            preview();
        };
        stripView->remember();
        addAndMakeVisible (*stripView);
    }

    void applyKeyFromControls()
    {
        // the chords move with the key; a major / minor switch keeps them (FL's key tab › Edit)
        const auto tonic = intValue (0);
        const auto delta = tonic - chordState.strip.tonic;
        for (auto& b : chordState.strip.blocks)
        {
            b.chord.root = chordstrip::pc (b.chord.root + delta);
            if (b.chord.bass >= 0)
                b.chord.bass = chordstrip::pc (b.chord.bass + delta);
            if (b.fixedBass >= 0)
                b.fixedBass = chordstrip::pc (b.fixedBass + delta);
        }
        chordState.strip.tonic = chordstrip::pc (tonic);
        chordState.strip.minor = intValue (1) == 1;
        if (stripView != nullptr)
            stripView->repaint();
    }

    // the typed progression (or a preset) becomes the blocks (FL's "Type a progression" + Accept)
    void stripFromText()
    {
        const auto chords = chordstrip::parseText (textValue (3).toStdString(), intValue (0), intValue (1) == 1);
        if (! chords)
            return;
        chordState.strip = chordstrip::fromChords (*chords, intValue (0), intValue (1) == 1, chordLength(), chordState.octave, chordState.smooth);
        chordState.selected.clear();
        chordState.snapBlocks.clear();
        {
            const juce::ScopedValueSetter<bool> quiet (updating, true);
            setValue (4, (double) chords->size());
        }
        if (stripView != nullptr)
        {
            stripView->remember(); // (round 190zk-C)
            stripView->repaint();
        }
    }

    // the progression field shows the blocks (FL's "Get current progression")
    void syncChordText()
    {
        setText (3, lynx::utf8text::toJuce (chordstrip::toText (chordState.strip)));
        setValue (2, 0);
        setValue (4, (double) chordState.strip.blocks.size());
        if (stripView != nullptr)
            stripView->repaint();
    }

    // FL's Generate: the chosen mode on every unlocked block
    void generateChords()
    {
        if (! chordState.advanced.fixSeed) // (FL's Fix generate seed: the knobs change the result, not a new draw)
        {
            ++chordState.seed;
            ++seed;
        }
        chordState.adventure = (float) value (5);
        chordstrip::generate (chordState.strip, existingNotes, chordGenOptions());
        setValue (0, chordState.strip.tonic);
        setValue (1, chordState.strip.minor ? 1 : 0);
        chordState.snapBlocks.clear();
        syncChordText();
        preview();
        if (stripView != nullptr)
            stripView->remember(); // (round 190zk-C: the strip's own undo)
    }

public:
    // (round 190kd: tests and the --prchord190kd shot)
    ChordToolState* chordStateForTests() noexcept { return stripView != nullptr ? &chordState : nullptr; }
    ChordStripView* chordViewForTests() noexcept { return stripView.get(); }
    void chordGenerateForTests() { generateChords(); }
    void chordChangedForTests() { syncChordText(); preview(); }

private:
    // --- applying ------------------------------------------------------------------------------

    std::optional<prtools::Score> chosenScore (const juce::String& folder, int choice, const prtools::Score& builtIn) const
    {
        if (choice <= 0)
            return builtIn;

        const auto key = folder + "#" + juce::String (choice);
        if (auto found = scoreCache.find (key); found != scoreCache.end())
            return found->second;

        auto score = scoreFolder (folder).load (choice - 1);
        if (score)
            scoreCache[key] = *score;
        return score;
    }

    std::int64_t generatorStart() const
    {
        if (indices.empty())
            return 0;

        std::int64_t start = std::numeric_limits<std::int64_t>::max();
        for (auto i : indices)
            if (i >= 0 && i < (int) originals.size())
                start = std::min (start, originals[(std::size_t) i].start);

        const auto bar = meter.bar();
        return start == std::numeric_limits<std::int64_t>::max() ? 0 : start / bar * bar;
    }

    void apply (Pattern& p)
    {
        using namespace notetools;
        status.clear();
        chordNames.clear();

        switch (tool)
        {
            case NoteTool::strum:
            {
                StrumOptions o;
                o.spread = (std::int64_t) std::llround (value (0) * ticksPerStep);
                o.curve = (float) value (1);
                o.velocityStep = (float) value (2);
                o.downward = on (3);
                o.alternate = on (4);
                o.keepEnds = on (5);
                strum (p, indices, o);
                break;
            }
            case NoteTool::arpeggiate:
            {
                static const std::int64_t stepTicks[] = { ppq, ppq / 2, ppq / 3, ppq / 4, ppq / 6, ppq / 8 };
                if (applyFlArpeggiator (p)) // (round 190jv: an FL pattern chosen: FL's arpeggiator tool instead)
                    break;
                ArpeggiateOptions o;
                o.step = stepTicks[juce::jlimit (0, 5, intValue (0))];
                o.gate = (float) value (1);
                o.direction = intValue (2);
                o.octaves = intValue (3);
                arpeggiate (p, indices, o);
                break;
            }
            case NoteTool::flip:
                flip (p, indices, on (0), on (2), on (1));
                break;
            case NoteTool::randomise:
            {
                RandomiseOptions o;
                o.velocity = (float) value (0);
                o.pan = (float) value (1);
                o.finePitch = (float) value (2);
                o.timing = (std::int64_t) std::llround (value (3) * ticksPerStep);
                o.length = (float) value (4);
                o.bipolar = on (5);
                o.modX = (float) value (6);
                o.modY = (float) value (7);
                o.release = (float) value (8);
                o.seed = seed;
                randomise (p, indices, o);
                break;
            }
            case NoteTool::scaleLevels:
                scaleLevels (p, indices, (Level) intValue (0), (float) value (1), (float) value (2), (float) value (3),
                             (float) value (4), (float) value (5));
                break;
            case NoteTool::limit:
            {
                LimitOptions o;
                o.lowKey = intValue (0);
                o.highKey = intValue (1);
                o.minVelocity = (float) value (2);
                o.maxVelocity = (float) value (3);
                o.root = intValue (5);
                o.scale = intValue (6);
                o.snap = intValue (7);
                o.wrap = on (9);
                o.transpose = intValue (10);
                limit (p, indices, o);
                break;
            }
            case NoteTool::quantize:
            {
                const auto groove = chosenScore ("Quantization", intValue (0), prtools::gridScore (grid, (float) value (1)));
                if (! groove)
                {
                    status = tr ("This template could not be read. Choose another file.");
                    break;
                }
                prtools::QuantizeOptions o;
                o.start = (float) value (2);
                o.durationMode = intValue (3);
                o.duration = (float) value (4);
                o.sensitivity = intValue (5);
                o.levels = levelStrengths (levelsAt);
                prtools::quantize (p, indices, *groove, o);
                break;
            }
            case NoteTool::chop:
            {
                const auto pattern = chosenScore ("Chopping", intValue (0), prtools::gridScore (grid));
                if (! pattern)
                {
                    status = tr ("This pattern could not be read. Choose another file.");
                    break;
                }
                prtools::ChopOptions o;
                o.timeMul = intValue (levelsAt - 1); // (the Time mul knob, just before the Levels row)
                o.levels = levelKnobStrengths (levelsAt);
                o.absolute = on (levelsAt + 6);
                o.groupNotes = on (levelsAt + 7);
                prtools::chop (p, indices, *pattern, o);
                break;
            }
            case NoteTool::flam:
            {
                prtools::FlamOptions o;
                o.time = intValue (1);
                o.velocity = juce::roundToInt (value (2) * 128.0);
                o.absolute = on (3);
                o.before = on (4);
                prtools::flam (p, indices, o, bpm);
                break;
            }
            case NoteTool::lfo:
            {
                prtools::LfoOptions o;
                o.shape = intValue (1);
                o.phase = juce::jlimit (0, 65535, juce::roundToInt (value (2) * 65536.0));
                o.startValue = juce::roundToInt (value (4) * 65536.0);
                o.startRange = juce::roundToInt (value (5) * 65536.0);
                o.startSpeed = 40960 - intValue (6);
                o.useEnd = on (8);
                o.endValue = juce::roundToInt (value (9) * 65536.0);
                o.endRange = juce::roundToInt (value (10) * 65536.0);
                o.endSpeed = 40960 - intValue (11);
                o.logSpeed = on (12);
                prtools::lfo (p, indices, (Level) intValue (0), o);
                break;
            }
            case NoteTool::claw:
            {
                prtools::ClawOptions o;
                o.period = intValue (0);
                o.trash = intValue (1);
                o.timeDistortion = juce::roundToInt (value (2) * 1024.0);
                o.stretch = on (3);
                o.removeShort = on (4);
                prtools::claw (p, indices, o);
                break;
            }
            case NoteTool::articulate:
            {
                prtools::ArticulateOptions o;
                o.multiply = juce::roundToInt (value (1) * 100.0);
                o.variation = juce::roundToInt (value (2) * 100.0);
                o.gap = intValue (3);
                o.seed = (std::uint32_t) intValue (4);
                o.useLengths = on (5);
                o.chopChords = on (6);
                prtools::articulate (p, indices, o, meter);
                break;
            }
            case NoteTool::riffMachine:
            {
                prtools::RiffOptions o;
                o.bars = intValue (0);
                o.onExistingNotes = on (1);
                o.channel = channel;
                o.start = generatorStart();
                const int stepToggles[] = { 3, 5, 7, 8, 9, 10, 11, 12 };
                for (int s = 0; s < 8; ++s)
                    o.enabled[s] = on ((std::size_t) stepToggles[s]);

                const auto progChoice = intValue (4), chordChoice = intValue (6);
                const auto builtInProg = prtools::builtInRiffProgressionCount(), builtInChord = prtools::builtInRiffChordCount();
                if (progChoice < builtInProg)
                    o.progression = prtools::builtInRiffProgression (progChoice);
                else if (auto s = chosenScore ("Chopping/Riff machine step 1", progChoice - builtInProg + 1, {}))
                    o.progression = *s;
                if (chordChoice < builtInChord)
                    o.chord = prtools::builtInRiffChord (chordChoice);
                else if (auto s = chosenScore ("Chopping/Riff machine step 2", chordChoice - builtInChord + 1, {}))
                    o.chord = *s;

                o.progressionChop.timeMul = dice.progressionMul;
                o.chordChop.timeMul = 4;
                o.arp.direction = dice.arpDirection;
                o.arp.step = dice.arpStep;
                o.levels.velocity = 0.2f;
                o.levels.seed = seed;
                o.flipTime = dice.flipTime;
                o.flipPitch = ! dice.flipTime;
                o.articulation = prtools::articulatePreset ((prtools::ArticulatePreset) dice.articulation);
                o.grooveOptions.start = 0.5f;
                o.fitRoot = intValue (13);
                o.fitScale = intValue (14) + 1;
                o.fit.lowKey = 36;
                o.fit.highKey = 84;
                prtools::riffMachine (p, indices, o, meter);
                break;
            }
            case NoteTool::euclidean:
            {
                static const std::int64_t stepTicks[] = { ppq, ppq / 2, ppq / 4, ppq / 8 };
                EuclideanOptions o;
                o.steps = intValue (0);
                o.pulses = intValue (1);
                o.rotation = intValue (2);
                o.stepTicks = stepTicks[juce::jlimit (0, 3, intValue (3))];
                o.start = generatorStart();
                o.length = (std::int64_t) intValue (4) * meter.bar();
                o.key = intValue (5);
                o.velocity = (float) value (6);
                o.gate = (float) value (7);
                o.accent = (float) value (8);
                o.channel = channel;
                euclidean (p, indices, o);
                break;
            }
            case NoteTool::humanize:
            {
                HumanizeOptions o;
                o.timing = intValue (0);
                o.velocity = (float) value (1);
                o.length = (float) value (2);
                o.softerOffbeats = on (3);
                o.seed = seed;
                humanize (p, indices, o);
                break;
            }
            case NoteTool::noteRepeat:
            {
                static const std::int64_t rates[] = { ppq, ppq / 2, ppq / 3, ppq / 4, ppq / 6, ppq / 8 };
                RepeatOptions o;
                o.rate = rates[juce::jlimit (0, 5, intValue (0))];
                o.gate = (float) value (1);
                o.decay = (float) value (2);
                o.pitchStep = intValue (3);
                repeatNotes (p, indices, o);
                break;
            }
            case NoteTool::chordProgression:
            {
                // FL's chord tool (round 190kd): the strip of chord blocks is the progression; the Piano roll's notes
                // that were there are treated as the spanner's "Non chord notes" says (core/ChordStrip.h)
                if (chordState.strip.blocks.empty())
                {
                    status = tr ("Type chords as Roman numerals, e.g. I-V-vi-IV or ii7 V7 Imaj7.");
                    break;
                }
                chordstrip::WriteOptions w;
                w.channel = channel;
                w.start = generatorStart();
                w.octave = intValue (7);
                w.main = chordState.main;
                w.bass = on (9);
                w.nonChord = chordState.nonChord;
                w.snapBlocks.assign (chordState.snapBlocks.begin(), chordState.snapBlocks.end());
                w.seed = chordState.seed;
                const auto r = intValue (8) - 1;
                if (r >= 0 && r < (int) rhythmPresets().size())
                    w.rhythm = rhythmPresets()[(std::size_t) r].cells;
                chordstrip::write (p, indices, chordState.strip, w);

                juce::StringArray names;
                for (const auto& b : chordState.strip.blocks)
                    names.add (lynx::utf8text::toJuce (chordstrip::blockName (chordState.strip, b, false)));
                chordNames = tr ("Chords") + ": " + names.joinIntoString ("  ");
                break;
            }
        }

        p.sortNotes();
    }

    void extraAction()
    {
        ++seed;

        if (tool == NoteTool::riffMachine)
        {
            juce::Random r ((juce::int64) seed * 7919);
            const juce::ScopedValueSetter<bool> quiet (updating, true);
            setValue (4, r.nextInt (juce::jmax (1, getCombo (4)->getNumItems())));
            setValue (6, r.nextInt (juce::jmax (1, getCombo (6)->getNumItems())));
            setValue (7, r.nextBool() ? 1 : 0);
            // (round 190vt: Mirror is row 8 and Levels row 9 now; the dice are drawn in the old order, so a seed throws the same)
            const auto levelsOn = r.nextBool();
            const auto mirrorOn = r.nextInt (3) == 0;
            setValue (8, mirrorOn ? 1 : 0);
            setValue (9, levelsOn ? 1 : 0);
            setValue (11, r.nextBool() ? 1 : 0);
            dice.progressionMul = 3 + r.nextInt (3);
            dice.arpDirection = r.nextInt (4);
            static const std::int64_t arpSteps[] = { ppq / 2, ppq / 4, ppq / 4, ppq / 8 };
            dice.arpStep = arpSteps[r.nextInt (4)];
            dice.flipTime = r.nextBool();
            dice.articulation = r.nextInt (3);
        }

        preview();
    }

    juce::ComboBox* getCombo (std::size_t i) const { return dynamic_cast<juce::ComboBox*> (editors[i].get()); }

    void updateInfo()
    {
        juce::String text;

        if (tool == NoteTool::chordProgression && ! indices.empty()) // (round 190kd: FL's Non chord notes decide)
            text = tr ("{0} notes found in the Piano roll: the spanner's Non chord notes says what happens to them. Accept keeps the result as one undo step.",
                       { juce::String ((int) indices.size()) });
        else if (noteToolGenerates (tool))
            text = indices.empty() ? tr ("Writes new notes on the selected channel. Accept keeps them as one undo step.")
                                   : tr ("Replaces {0} notes of the selected channel. Accept keeps the result as one undo step.",
                                         { juce::String ((int) indices.size()) });
        else
            text = indices.size() == 1 ? tr ("1 note. Changes are heard and seen right away; Accept keeps them as one undo step.")
                                       : tr ("{0} notes. Changes are heard and seen right away; Accept keeps them as one undo step.",
                                             { juce::String ((int) indices.size()) });

        if (status.isNotEmpty())
            text = status;
        else if (chordNames.isNotEmpty())
            text << "\n" << chordNames;

        info.setText (text, juce::dontSendNotification);
    }

    bool patternStillThere() const { return patternIndex < (int) engine.getSong().patterns.size(); }

    void restore()
    {
        if (patternStillThere())
            engine.editSong ([this] (Song& s) { s.patterns[(std::size_t) patternIndex].notes = originals; }, false);
    }

    void updateEnablement()
    {
        const auto enable = [this] (std::size_t c, bool yes) {
            editors[c]->setEnabled (yes);
            labels[c]->setEnabled (yes);
        };

        if (tool == NoteTool::lfo)
            for (std::size_t c = 9; c <= 12; ++c)
                enable (c, on (8));
        else if (tool == NoteTool::quantize)
            enable (1, intValue (0) == 0); // the swing applies to the grid template
        else if (tool == NoteTool::riffMachine)
        {
            enable (4, on (3));
            enable (6, on (5));
            enable (13, on (12));
            enable (14, on (12));
        }
    }

    void preview()
    {
        updateEnablement();

        if (patternStillThere())
            engine.editSong ([this] (Song& s) {
                auto& p = s.patterns[(std::size_t) patternIndex];
                p.notes = originals;
                apply (p);
            }, false);

        updateInfo();
    }

    void accept()
    {
        if (patternStillThere())
        {
            restore();
            // round 190td (item 72): FL's names for its tools' steps (capture F5: "piano roll quantize", "piano roll
            // chopping", "piano roll randomize"); the others from what changed
            const auto action = tool == NoteTool::quantize    ? undonames::Action::noteQuantizeFull
                                : tool == NoteTool::chop      ? undonames::Action::noteChop
                                : tool == NoteTool::randomise ? undonames::Action::noteRandomize
                                                              : undonames::Action::none;
            engine.editSong (action, [this] (Song& s) { apply (s.patterns[(std::size_t) patternIndex]); });
        }

        accepted = true;
        close();
    }

    void close()
    {
        if (! accepted)
            restore();
        accepted = true; // nothing left to undo in the destructor

        if (onFinished)
            onFinished();

        closeToolWindowOf (*this);
    }

    AudioEngine& engine;
    NoteTool tool;
    std::vector<int> indices;
    std::int64_t grid;
    int patternIndex = 0, channel = 0;
    Meter meter; // (round 190fg: the song's, for bar lengths)
    double bpm = 130.0;
    std::vector<Note> originals;
    std::uint32_t seed = 1;
    bool accepted = false, updating = false;
    std::size_t levelsAt = 0;
    juce::String status, chordNames;
    // FL's chord tool (round 190kd): its state and the strip of chord blocks
    ChordToolState chordState;
    std::unique_ptr<ChordStripView> stripView;
    std::vector<Note> existingNotes; // the notes the tool found, from the progression's start
    mutable std::map<juce::String, prtools::Score> scoreCache;

    struct Dice // the riff machine's hidden choices, changed by "Throw dice"
    {
        int progressionMul = 4, arpDirection = 0, articulation = 0;
        std::int64_t arpStep = ppq / 4;
        bool flipTime = false;
    } dice;

    std::vector<Control> controls;
    std::vector<std::unique_ptr<juce::Label>> labels;
    std::vector<std::unique_ptr<juce::Component>> editors;
    juce::Label title, info;
    juce::TextButton acceptButton { tr ("Accept") }, resetButton { tr ("Reset") }, cancelButton { tr ("Cancel") };
    juce::TextButton extraButton;
};
} // namespace

const char* noteToolTitle (NoteTool tool)
{
    switch (tool)
    {
        case NoteTool::strum: return TR_NOOP ("Strum");
        case NoteTool::arpeggiate: return TR_NOOP ("Arpeggiate");
        case NoteTool::flip: return TR_NOOP ("Flip");
        case NoteTool::randomise: return TR_NOOP ("Randomize");
        case NoteTool::scaleLevels: return TR_NOOP ("Scale levels");
        case NoteTool::limit: return TR_NOOP ("Limit");
        case NoteTool::quantize: return TR_NOOP ("Quantize");
        case NoteTool::chop: return TR_NOOP ("Chop");
        case NoteTool::flam: return TR_NOOP ("Flam");
        case NoteTool::lfo: return TR_NOOP ("LFO");
        case NoteTool::claw: return TR_NOOP ("Claw machine");
        case NoteTool::articulate: return TR_NOOP ("Articulate");
        case NoteTool::riffMachine: return TR_NOOP ("Riff machine");
        case NoteTool::chordProgression: return TR_NOOP ("Chord progression");
        case NoteTool::euclidean: return TR_NOOP ("Euclidean rhythm");
        case NoteTool::humanize: return TR_NOOP ("Humanize");
        case NoteTool::noteRepeat: return TR_NOOP ("Note repeater");
    }
    return "";
}

bool noteToolGenerates (NoteTool tool) noexcept
{
    return tool == NoteTool::riffMachine || tool == NoteTool::chordProgression || tool == NoteTool::euclidean;
}

std::unique_ptr<juce::Component> makeNoteToolPanel (AudioEngine& engine, NoteTool tool, std::vector<int> indices, std::int64_t grid)
{
    return std::make_unique<NoteToolPanel> (engine, tool, std::move (indices), grid);
}

bool noteToolChooseForSnapshot (juce::Component& panel, const juce::String& control, const juce::String& item)
{
    auto* tool = dynamic_cast<NoteToolPanel*> (&panel);
    return tool != nullptr && tool->chooseForSnapshot (control, item);
}

ChordToolState* noteToolChordStateForSnapshot (juce::Component& panel)
{
    auto* tool = dynamic_cast<NoteToolPanel*> (&panel);
    return tool != nullptr ? tool->chordStateForTests() : nullptr;
}

ChordStripView* noteToolChordViewForSnapshot (juce::Component& panel)
{
    auto* tool = dynamic_cast<NoteToolPanel*> (&panel);
    return tool != nullptr ? tool->chordViewForTests() : nullptr;
}

void noteToolChordGenerateForSnapshot (juce::Component& panel)
{
    if (auto* tool = dynamic_cast<NoteToolPanel*> (&panel))
        tool->chordGenerateForTests();
}

juce::PopupMenu noteToolPresetMenuForSnapshot (juce::Component& panel)
{
    for (auto* child : panel.getChildren())
    {
        if (auto* slider = dynamic_cast<PresetSlider*> (child); slider != nullptr && ! slider->presets.empty())
            return slider->presetMenu();
        if (auto menu = noteToolPresetMenuForSnapshot (*child); menu.getNumItems() > 0)
            return menu;
    }
    return {};
}

juce::ComboBox* noteToolLongestChoiceForSnapshot (juce::Component& panel)
{
    juce::ComboBox* best = nullptr;
    for (auto* child : panel.getChildren())
        if (auto* box = dynamic_cast<juce::ComboBox*> (child); box != nullptr && (best == nullptr || box->getNumItems() > best->getNumItems()))
            best = box;
    return best;
}

void showNoteTool (AudioEngine& engine, NoteTool tool, std::vector<int> indices, std::int64_t grid, std::function<void()> onFinished)
{
    if (indices.empty() && ! noteToolGenerates (tool))
        return;

    auto panel = std::make_unique<NoteToolPanel> (engine, tool, std::move (indices), grid);
    panel->onFinished = std::move (onFinished);
    openToolWindow (std::move (panel), tr (noteToolTitle (tool)), "notetool");
}
} // namespace lynx
