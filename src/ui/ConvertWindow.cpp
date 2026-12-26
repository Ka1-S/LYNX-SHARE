#include "ui/ConvertWindow.h"

#include <algorithm>
#include <array>

#include "engine/AacEncoder.h"
#include "engine/SafeText.h"
#include "ui/I18n.h"
#include "ui/SettingsPages.h"
#include "ui/Theme.h"

namespace lynx::convertui
{
using namespace convert;

namespace
{
juce::Font bodyFont() { return theme::font (theme::type::body); }
juce::Font smallFont() { return theme::font (theme::type::small); }
int textWidth (const juce::Font& font, const juce::String& text) { return juce::GlyphArrangement::getStringWidthInt (font, text); }

class Panel final : public juce::Component,
                    public juce::FileDragAndDropTarget,
                    private juce::ListBoxModel
{
public:
    Panel()
    {
        setComponentID ("convert.panel");
        auto button = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, const char* id) {
            b.setButtonText (text);
            b.setTooltip (tip);
            b.setComponentID (juce::String ("convert.") + id);
            addAndMakeVisible (b);
        };
        button (addFiles, tr ("Add files..."), tr ("Choose audio files to convert. You can also drop files and folders on the list"), "addFiles");
        button (addFolder, tr ("Add folder..."), tr ("Choose a folder: every audio file in it goes into the list"), "addFolder");
        button (remove, tr ("Remove"), tr ("Takes the selected files out of the list. The files themselves stay"), "remove");
        button (clear, tr ("Clear list"), tr ("Empties the list. The files themselves stay"), "clear");
        button (savePreset, tr ("Save as..."), tr ("Keeps the choices of this window under a name"), "savePreset");
        button (deletePreset, tr ("Delete"), tr ("Removes the chosen preset"), "deletePreset");
        button (chooseFolder, tr ("Choose..."), tr ("The folder the new files go to"), "chooseFolder");
        button (go, tr ("Convert"), {}, "go");
        button (cancel, tr ("Cancel"), tr ("Stops now. Files that are finished stay, unfinished ones are not kept"), "cancel");
        button (openFolder, tr ("Open folder"), tr ("Opens the folder with the new files"), "openFolder");

        auto toggle = [this] (juce::ToggleButton& t, const juce::String& text, const juce::String& tip, const char* id) {
            t.setButtonText (text);
            t.setTooltip (tip);
            t.setComponentID (juce::String ("convert.") + id);
            addAndMakeVisible (t);
        };
        toggle (subfolders, tr ("With subfolders"), tr ("An added folder also brings the audio files of the folders inside it"), "subfolders");
        toggle (beside, tr ("Next to each source file"), {}, "beside");
        toggle (inFolder, tr ("Into one folder"), {}, "inFolder");
        beside.setRadioGroupId (5481, juce::dontSendNotification);
        inFolder.setRadioGroupId (5481, juce::dontSendNotification);
        toggle (keepFolders, tr ("Make the same subfolders there"), tr ("Files from an added folder keep their place below it"), "keepFolders");
        toggle (details, tr ("Keep tags, markers and loops"), tr ("Title, artist, markers and loop points go along where the new format can hold them"), "details");

        auto combo = [this] (juce::Label& label, const juce::String& text, juce::ComboBox& box, const juce::StringArray& items, const juce::String& tip, const char* id) {
            settingsui::styleLabel (label, text);
            label.setMinimumHorizontalScale (1.0f);
            label.setBorderSize ({ 1, 0, 1, 5 }); // (its text starts where the controls do)
            addAndMakeVisible (label);
            if (! items.isEmpty())
                box.addItemList (items, 1);
            box.setTooltip (tip);
            box.setComponentID (juce::String ("convert.") + id);
            addAndMakeVisible (box);
        };
        const auto same = tr ("Same as the source");
        combo (presetLabel, tr ("Preset"), presets, {}, tr ("Sets every choice of this window as it was when the preset was saved"), "preset");
        presets.setTextWhenNothingSelected (tr ("Choose a preset..."));
        presets.setTextWhenNoChoicesAvailable (tr ("No presets yet"));
        combo (formatLabel, tr ("Format"), format, {}, {}, "format");
        for (int f = 0; f < exportopts::formatCount; ++f)
            if ((exportopts::Format) f != exportopts::Format::aac || aac::available())
                format.addItem (exportopts::formatName ((exportopts::Format) f), f + 1);
        combo (qualityLabel, {}, quality, {}, {}, "quality");
        juce::StringArray rates { same };
        for (const auto r : exportopts::sampleRates())
            rates.add (juce::String ((int) r) + " Hz");
        combo (rateLabel, tr ("Sample rate"), rate, rates, {}, "rate");
        combo (channelsLabel, tr ("Channels"), channels, { same, tr ("Mono (both sides mixed)"), tr ("Stereo") }, {}, "channels");
        combo (ditherLabel, tr ("Dither"), dither, { tr ("Off"), tr ("TPDF"), tr ("TPDF + noise shaping"), tr ("Rectangular"), tr ("Psychoacoustic (F-weighted)") },
               tr ("Hides the rounding noise of 16 and 24 bit files (noise shaping moves it where the ear is least sensitive)"), "dither");
        combo (takenLabel, tr ("Name taken"), taken, { tr ("Add a number"), tr ("Skip the file") }, tr ("What to do when a file with the new name is there already. LYNX SHARE never replaces it"), "taken");
        combo (levelLabel, tr ("Level"), level, {}, tr ("Raises or lowers each file as a whole"), "level");
        level.addItem (tr ("Unchanged"), 1);
        level.addItem (tr ("Peak at {0} dB", { "0" }), 2);
        level.addItem (tr ("Peak at {0} dB", { "-1" }), 3);
        level.addItem (tr ("Peak at {0} dB", { "-3" }), 4);
        for (const auto l : { -14, -16, -23 })
            level.addItem (tr ("Loudness {0} LUFS", { juce::String (l) }), 5 + (l == -14 ? 0 : l == -16 ? 1 : 2));
        combo (silenceLabel, tr ("Silence at the ends"), silence, { tr ("Keep"), tr ("Cut below {0} dB", { "-80" }), tr ("Cut below {0} dB", { "-60" }), tr ("Cut below {0} dB", { "-40" }) }, {}, "silence");
        combo (fadeLabel, tr ("Fade in and out"), fade, { tr ("Off"), "5 ms", "20 ms", "100 ms", "1 s", "3 s" }, {}, "fade");

        settingsui::styleLabel (nameLabel, tr ("File name"));
        nameLabel.setBorderSize ({ 1, 0, 1, 5 });
        addAndMakeVisible (nameLabel);
        for (auto* e : { &name, &folder })
        {
            settingsui::styleEditor (*e);
            addAndMakeVisible (*e);
        }
        name.setTooltip (tr ("The new file's name. $name is the source file's name; a right-click lists the other wildcards"));
        for (auto* l : { &formatTitle, &placeTitle, &soundTitle })
        {
            l->setFont (theme::font (theme::type::body, true));
            l->setColour (juce::Label::textColourId, theme::colour::textPrimary);
            l->setBorderSize ({ 1, 0, 1, 5 });
            addAndMakeVisible (*l);
        }
        formatTitle.setText (tr ("Convert to"), juce::dontSendNotification);
        placeTitle.setText (tr ("Save to"), juce::dontSendNotification);
        soundTitle.setText (tr ("Sound"), juce::dontSendNotification);
        status.setBorderSize ({ 1, 0, 1, 5 });
        status.setFont (bodyFont());
        status.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (status);

        list.setModel (this);
        list.setRowHeight (24);
        list.setMultipleSelectionEnabled (true);
        list.setColour (juce::ListBox::backgroundColourId, theme::colour::bg0);
        list.setComponentID ("convert.list");
        addAndMakeVisible (list);
        setSize (920, 660);
    }

    void show (std::vector<Row> r, const Settings& s, bool isRunning)
    {
        rows = std::move (r);
        settings = s;
        running = isRunning;
        refresh();
        list.updateContent();
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        // the list's head
        g.setColour (theme::colour::bg3);
        g.fillRect (head);
        g.setFont (smallFont());
        g.setColour (theme::colour::textSecondary);
        const auto c = columns (head.getWidth());
        g.drawText (tr ("File"), head.withX (head.getX() + 10).withWidth (c[0] - 14), juce::Justification::centredLeft);
        g.drawText (tr ("Source"), head.withX (head.getX() + c[0]).withWidth (c[1] - 8), juce::Justification::centredLeft);
        g.drawText (tr ("New file"), head.withX (head.getX() + c[0] + c[1]).withWidth (c[2] - 10), juce::Justification::centredLeft);
        g.setColour (theme::colour::border);
        g.drawRect (head.getUnion (list.getBounds()).expanded (1));
        for (const auto x : dividers)
            g.fillRect (x, dividerTop, 1, dividerBottom - dividerTop);
        g.fillRect (0, footerTop, getWidth(), 1);
        if (running || over())
        {
            // the whole list's progress
            g.setColour (theme::colour::bg0);
            g.fillRoundedRectangle (bar.toFloat(), 3.0f);
            g.setColour (theme::colour::accent);
            g.fillRoundedRectangle (bar.toFloat().withWidth ((float) bar.getWidth() * overall()), 3.0f);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (rows.empty() || dropping)
        {
            const auto area = list.getBounds().reduced (12);
            juce::Path frame, dashed;
            frame.addRoundedRectangle (area.toFloat(), 6.0f);
            const float dash[] { 6.0f, 5.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, frame, dash, 2);
            g.setColour (dropping ? theme::colour::accent : theme::colour::borderStrong);
            g.fillPath (dashed);
            if (rows.empty())
            {
                auto text = area.withSizeKeepingCentre (area.getWidth() - 20, 50);
                g.setColour (theme::colour::textPrimary);
                g.setFont (theme::font (theme::type::title, true));
                g.drawText (tr ("Drop audio files or folders here"), text.removeFromTop (26), juce::Justification::centred);
                g.setColour (theme::colour::textSecondary);
                g.setFont (bodyFont());
                g.drawText (tr ("The source files are never changed."), text, juce::Justification::centred);
            }
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        dividers.clear();
        auto put = [] (juce::Rectangle<int>& row, juce::Button& b, int width, bool right = false) {
            b.setBounds (right ? row.removeFromRight (width) : row.removeFromLeft (width));
            right ? row.removeFromRight (8) : row.removeFromLeft (8);
        };
        auto fit = [] (juce::TextButton& b) { return juce::jmax (84, textWidth (bodyFont(), b.getButtonText()) + 28); };
        auto fitToggle = [] (juce::ToggleButton& t) { return textWidth (bodyFont(), t.getButtonText()) + 34; };

        // the foot: what is going on and the buttons
        auto foot = r.removeFromBottom (52);
        footerTop = foot.getY();
        foot = foot.reduced (14, 11);
        put (foot, go, juce::jmax (120, fit (go)), true);
        put (foot, cancel, fit (cancel), true);
        put (foot, openFolder, fit (openFolder), true);
        if (running || over())
        {
            bar = foot.removeFromBottom (6).withTrimmedRight (12);
            foot.removeFromBottom (2);
        }
        status.setBounds (foot);

        // the choices: three columns
        auto area = r.removeFromBottom (8 * rowStep + 14).reduced (14, 0);
        area.removeFromBottom (10);
        auto presetRow = area.removeFromTop (rowHeight);
        area.removeFromTop (rowStep - rowHeight + 4);
        presetLabel.setBounds (presetRow.removeFromLeft (textWidth (bodyFont(), presetLabel.getText()) + 14));
        presets.setBounds (presetRow.removeFromLeft (230));
        presetRow.removeFromLeft (8);
        put (presetRow, savePreset, fit (savePreset));
        put (presetRow, deletePreset, fit (deletePreset));
        const auto gap = 28, width = (area.getWidth() - 2 * gap) / 3;
        auto a = area.removeFromLeft (width);
        dividers.push_back (area.getX() + gap / 2);
        area.removeFromLeft (gap);
        auto b = area.removeFromLeft (width);
        dividers.push_back (area.getX() + gap / 2);
        area.removeFromLeft (gap);
        auto c = area;
        dividerTop = a.getY();
        dividerBottom = a.getBottom();
        auto line = [] (juce::Rectangle<int>& column) {
            const auto l = column.removeFromTop (rowHeight);
            column.removeFromTop (rowStep - rowHeight);
            return l;
        };
        auto rowOf = [&line] (juce::Rectangle<int>& column, juce::Label& label, juce::Component& box, int labelWidth) {
            auto l = line (column);
            label.setBounds (l.removeFromLeft (labelWidth));
            box.setBounds (l);
        };
        formatTitle.setBounds (line (a));
        const auto wa = theme::labelColumnWidth ({ &formatLabel, &qualityLabel, &rateLabel, &channelsLabel, &ditherLabel }, 84, width / 2);
        rowOf (a, formatLabel, format, wa);
        rowOf (a, qualityLabel, quality, wa);
        rowOf (a, rateLabel, rate, wa);
        rowOf (a, channelsLabel, channels, wa);
        rowOf (a, ditherLabel, dither, wa);

        placeTitle.setBounds (line (b));
        beside.setBounds (line (b));
        {
            inFolder.setBounds (line (b));
            auto l = line (b).withTrimmedLeft (22);
            const auto w = juce::jmin (fit (chooseFolder), l.getWidth() / 2);
            chooseFolder.setBounds (l.removeFromRight (w));
            l.removeFromRight (6);
            folder.setBounds (l);
        }
        keepFolders.setBounds (line (b).withTrimmedLeft (22));
        const auto wb = theme::labelColumnWidth ({ &nameLabel, &takenLabel }, 84, width / 2);
        rowOf (b, nameLabel, name, wb);
        rowOf (b, takenLabel, taken, wb);

        soundTitle.setBounds (line (c));
        const auto wc = theme::labelColumnWidth ({ &levelLabel, &silenceLabel, &fadeLabel }, 118, width / 2);
        rowOf (c, levelLabel, level, wc);
        rowOf (c, silenceLabel, silence, wc);
        rowOf (c, fadeLabel, fade, wc);
        details.setBounds (line (c));

        // the list with its buttons
        r = r.reduced (14, 0);
        r.removeFromTop (10);
        auto top = r.removeFromTop (28);
        put (top, addFiles, fit (addFiles));
        put (top, addFolder, fit (addFolder));
        put (top, subfolders, juce::jmin (fitToggle (subfolders), top.getWidth()));
        put (top, clear, fit (clear), true);
        put (top, remove, fit (remove), true);
        r.removeFromTop (8);
        r.removeFromBottom (12);
        head = r.removeFromTop (22);
        list.setBounds (r);
    }

    // --- drops -------------------------------------------------------------------------------------------------------
    bool isInterestedInFileDrag (const juce::StringArray&) override { return ! running; }
    void fileDragEnter (const juce::StringArray&, int, int) override { setDropping (true); }
    void fileDragExit (const juce::StringArray&) override { setDropping (false); }
    void filesDropped (const juce::StringArray&, int, int) override { setDropping (false); }

private:
    static constexpr int rowHeight = 24, rowStep = 29;

    void setDropping (bool on)
    {
        dropping = on;
        repaint();
    }
    int finished() const
    {
        return (int) std::count_if (rows.begin(), rows.end(), [] (const Row& r) { return r.state != State::waiting && r.state != State::running; });
    }
    bool over() const { return ! running && ! rows.empty() && finished() == (int) rows.size(); }
    float overall() const
    {
        auto sum = 0.0f;
        for (const auto& r : rows)
            sum += r.state == State::waiting ? 0.0f : r.state == State::running ? r.progress : 1.0f;
        return rows.empty() ? 0.0f : sum / (float) rows.size();
    }

    // the choices as the window shows them
    void refresh()
    {
        using F = exportopts::Format;
        const auto& o = settings.out;
        const auto quiet = juce::dontSendNotification;
        format.setSelectedId ((int) o.format + 1, quiet);
        const auto pcm = o.format == F::wav || o.format == F::flac || o.format == F::aiff;
        settingsui::styleLabel (qualityLabel, pcm ? tr ("Bit depth") : tr ("Bitrate"));
        quality.clear (quiet);
        if (pcm)
        {
            quality.addItem (tr ("Same as the source"), 1);
            quality.addItem (tr ("16 bits (integer)"), 16);
            quality.addItem (tr ("24 bits (integer)"), 24);
            if (o.format == F::wav)
                quality.addItem (tr ("32 bits (float)"), 32);
            quality.setSelectedId (settings.bits == 0 ? 1 : settings.bits, quiet);
        }
        else
        {
            const auto& list_ = o.format == F::mp3 ? exportopts::mp3Bitrates() : o.format == F::ogg ? exportopts::oggBitrates() : exportopts::aacBitrates();
            for (const auto k : list_)
                quality.addItem (juce::String (k) + " kbps", k);
            if (o.format == F::mp3)
                for (int q = 0; q <= 9; ++q)
                    quality.addItem (tr ("VBR (quality {0})", { juce::String (q) }), 1000 + q);
            quality.setSelectedId (o.format == F::mp3 ? (o.mp3Vbr >= 0 ? 1000 + o.mp3Vbr : o.mp3Kbps) : o.format == F::ogg ? o.oggKbps : o.aacKbps, quiet);
        }
        const auto& rs = exportopts::sampleRates();
        const auto at = std::find (rs.begin(), rs.end(), (double) settings.rate);
        rate.setSelectedId (settings.rate == 0 || at == rs.end() ? 1 : 2 + (int) (at - rs.begin()), quiet);
        channels.setSelectedId (settings.channels + 1, quiet);
        dither.setSelectedId ((int) o.dither + 1, quiet);
        dither.setEnabled (pcm && settings.bits != 32);
        beside.setToggleState (settings.besideSource, quiet);
        inFolder.setToggleState (! settings.besideSource, quiet);
        folder.setText (lynx::utf8text::toJuce (settings.folder), false);
        for (juce::Component* c : { (juce::Component*) &folder, (juce::Component*) &chooseFolder, (juce::Component*) &keepFolders })
            c->setEnabled (! settings.besideSource);
        keepFolders.setToggleState (settings.keepFolders, quiet);
        subfolders.setToggleState (settings.subfolders, quiet);
        name.setText (lynx::utf8text::toJuce (settings.name), false);
        taken.setSelectedId ((int) settings.taken + 1, quiet);
        level.setSelectedId (1, quiet);
        silence.setSelectedId (1, quiet);
        fade.setSelectedId (1, quiet);
        details.setToggleState (settings.details, quiet);

        const auto any = ! rows.empty(), finishedAll = over();
        if (running) // (the choices were taken when the work began)
            for (juce::Component* c : { (juce::Component*) &format, (juce::Component*) &quality, (juce::Component*) &rate, (juce::Component*) &channels, (juce::Component*) &dither, (juce::Component*) &beside,
                                        (juce::Component*) &inFolder, (juce::Component*) &folder, (juce::Component*) &chooseFolder, (juce::Component*) &keepFolders, (juce::Component*) &name,
                                        (juce::Component*) &taken, (juce::Component*) &level, (juce::Component*) &silence, (juce::Component*) &fade, (juce::Component*) &details })
                c->setEnabled (false);
        for (juce::Component* c : { (juce::Component*) &addFiles, (juce::Component*) &addFolder, (juce::Component*) &subfolders, (juce::Component*) &presets, (juce::Component*) &savePreset })
            c->setEnabled (! running);
        clear.setEnabled (any && ! running);
        remove.setEnabled (any && ! running && list.getNumSelectedRows() > 0);
        deletePreset.setEnabled (false);
        cancel.setVisible (running);
        openFolder.setVisible (finishedAll);
        go.setEnabled (any && ! running && ! finishedAll);
        go.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        go.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);

        juce::String s;
        if (running || finishedAll)
        {
            s = tr ("{0} of {1} files", { juce::String (finished()), juce::String ((int) rows.size()) });
            if (const auto bad = std::count_if (rows.begin(), rows.end(), [] (const Row& r) { return r.state == State::failed; }); bad > 0)
                s << "  |  " << tr ("{0} not converted", { juce::String ((int) bad) });
        }
        else if (any)
        {
            auto seconds = 0.0;
            for (const auto& r : rows)
                seconds += r.seconds;
            s = tr ("{0} files", { juce::String ((int) rows.size()) }) + "  |  " + juce::String (exportopts::formatDuration (seconds));
        }
        status.setText (s, quiet);
    }

    // --- the list ----------------------------------------------------------------------------------------------------
    static std::array<int, 3> columns (int width)
    {
        const auto a = width * 34 / 100, b = width * 27 / 100;
        return { a, b, width - a - b };
    }
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int index, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (index < 0 || index >= (int) rows.size())
            return;
        const auto& r = rows[(std::size_t) index];
        if (selected)
            g.fillAll (theme::colour::accent.withAlpha (theme::alpha::wash));
        else if (index % 2 == 1)
            g.fillAll (theme::colour::bg1);
        const auto c = columns (width);
        auto cell = [&c, height] (int column) {
            const auto x = column == 0 ? 10 : column == 1 ? c[0] : c[0] + c[1];
            return juce::Rectangle<int> (x, 0, c[(std::size_t) column] - (column == 0 ? 20 : 10), height);
        };
        g.setFont (bodyFont());
        g.setColour (theme::colour::textPrimary);
        g.drawText (r.source.getFileName(), cell (0), juce::Justification::centredLeft, true);
        g.setColour (theme::colour::textSecondary);
        g.setFont (smallFont());
        g.drawText (r.format, cell (1), juce::Justification::centredLeft, true);

        auto last = cell (2);
        g.setFont (bodyFont());
        switch (r.state)
        {
            case State::waiting:
                g.setColour (theme::colour::textSecondary);
                g.drawText (r.target, last, juce::Justification::centredLeft, true);
                break;
            case State::running:
            {
                const auto percent = juce::String (juce::roundToInt (r.progress * 100.0f)) + " %";
                g.setColour (theme::colour::textPrimary);
                g.drawText (percent, last.removeFromRight (44), juce::Justification::centredRight);
                const auto track = last.withTrimmedRight (6).withSizeKeepingCentre (last.getWidth() - 6, 6).toFloat();
                g.setColour (theme::colour::bg4);
                g.fillRoundedRectangle (track, 3.0f);
                g.setColour (theme::colour::accent);
                g.fillRoundedRectangle (track.withWidth (track.getWidth() * r.progress), 3.0f);
                break;
            }
            case State::done:
            {
                auto mark = last.removeFromLeft (18).toFloat().withSizeKeepingCentre (10.0f, 8.0f);
                juce::Path tick;
                tick.startNewSubPath (mark.getX(), mark.getCentreY());
                tick.lineTo (mark.getX() + 3.5f, mark.getBottom());
                tick.lineTo (mark.getRight(), mark.getY());
                g.setColour (theme::colour::ledOn);
                g.strokePath (tick, juce::PathStrokeType (1.8f));
                g.setColour (theme::colour::textPrimary);
                g.drawText (r.target + (r.note.isNotEmpty() ? "  (" + r.note + ")" : juce::String()), last, juce::Justification::centredLeft, true);
                break;
            }
            case State::cancelled:
                g.setColour (theme::colour::textDisabled);
                g.drawText (tr ("Cancelled"), last, juce::Justification::centredLeft, true);
                break;
            case State::skipped:
            case State::failed:
                g.setColour (theme::colour::warning);
                g.setFont (theme::font (theme::type::body, true));
                g.drawText ("!", last.removeFromLeft (18).withTrimmedRight (8), juce::Justification::centred);
                g.setFont (bodyFont());
                g.drawText (r.note, last, juce::Justification::centredLeft, true);
                break;
        }
    }

    std::vector<Row> rows;
    Settings settings;
    bool running = false, dropping = false;
    juce::Rectangle<int> head, bar;
    std::vector<int> dividers;
    int dividerTop = 0, dividerBottom = 0, footerTop = 0;

    juce::TextButton addFiles, addFolder, remove, clear, savePreset, deletePreset, chooseFolder, go, cancel, openFolder;
    juce::ToggleButton subfolders, beside, inFolder, keepFolders, details;
    juce::Label presetLabel, formatLabel, qualityLabel, rateLabel, channelsLabel, ditherLabel, nameLabel, takenLabel, levelLabel, silenceLabel, fadeLabel;
    juce::Label formatTitle, placeTitle, soundTitle, status;
    juce::ComboBox presets, format, quality, rate, channels, dither, taken, level, silence, fade;
    juce::TextEditor name, folder;
    juce::ListBox list;
};
} // namespace

std::unique_ptr<juce::Component> makeForShot (const std::vector<Row>& rows, const Settings& settings, bool running)
{
    auto panel = std::make_unique<Panel>();
    panel->show (rows, settings, running);
    return panel;
}
} // namespace lynx::convertui
