#include "ui/ConvertWindow.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <set>
#include <thread>

#include "core/ConvertNames.h"
#include "core/ConvertPresets.h"
#include "engine/AacEncoder.h"
#include "engine/AudioEngine.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"
#include "engine/SampleLibrary.h"
#include "platform/Paths.h"
#include "ui/BrowserFileDrop.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/Notices.h"
#include "ui/SettingsPages.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"
#include "ui/WindowOwner.h"

namespace lynx::convertui
{
using namespace convert;

namespace
{
juce::Font bodyFont() { return theme::font (theme::type::body); }
juce::Font smallFont() { return theme::font (theme::type::small); }
int textWidth (const juce::Font& font, const juce::String& text) { return juce::GlyphArrangement::getStringWidthInt (font, text); }
juce::String sentence (const juce::String& text) { return text.substring (0, 1).toUpperCase() + text.substring (1); }
constexpr const char* windowKey = "convertaudio";
juce::File presetsFile() { return platform::settingsFile ("convert-presets.txt"); }
juce::File lastChoicesFile() { return platform::settingsFile ("convert-settings.txt"); }

// "WAV, 24-bit, 48 kHz, stereo"
juce::String channelsText (int channels) { return channels == 1 ? tr ("mono") : channels == 2 ? tr ("stereo") : tr ("{0} channels", { juce::String (channels) }); }
juce::String loudnessText (double lufs) { return tr ("Loudness") + " " + juce::String (lufs) + " LUFS"; }
juce::String bitsText (const Facts& f) { return f.floating ? tr ("32-bit float").replace ("32", juce::String (f.bits)) : tr ("16-bit").replace ("16", juce::String (f.bits)); }
juce::String describe (const Row& r)
{
    const auto type = r.source.getFileExtension().trimCharactersAtStart (".").toUpperCase();
    if (r.facts.rate == 0)
        return type + ", " + tr ("can't be read");
    return type + (r.facts.bits > 0 ? ", " + bitsText (r.facts) : juce::String()) + ", " + juce::String (exportnaming::khzText (r.facts.rate)) + " kHz, " + channelsText (r.facts.channels);
}

// What the new file is where it can't be what was asked for (FLAC holds no 32 bit float, MP3 no 96 kHz and no surround)
juce::String differences (const Row& r, const Settings& s)
{
    if (r.facts.rate == 0)
        return {};
    const auto shape = shapeOf (r.facts, s);
    juce::String text;
    if (s.bits == 0 && shape.bits > 0 && r.facts.bits > 0 && (shape.bits < r.facts.bits || shape.floating != r.facts.floating))
        text << ", " << bitsText (shape);
    if (shape.rate != (s.rate > 0 ? s.rate : r.facts.rate))
        text << ", " << juce::String (exportnaming::khzText (shape.rate)) << " kHz";
    if (shape.channels != (s.channels > 0 ? s.channels : r.facts.channels))
        text << ", " << channelsText (shape.channels);
    return text;
}

// Finds the audio files of what was dropped or chosen and reads their headers, on a thread of its own (a sample folder on
// a slow drive takes a while)
class Finder
{
public:
    ~Finder()
    {
        stop = true;
        if (thread.joinable())
            thread.join();
    }
    void add (const juce::Array<juce::File>& items, bool subfolders)
    {
        {
            const std::lock_guard<std::mutex> lock (mutex);
            for (const auto& i : items)
                queue.push_back ({ i, subfolders });
            if (busy || queue.empty())
                return;
            busy = true;
        }
        if (thread.joinable())
            thread.join();
        thread = std::thread ([this] { work(); });
    }
    bool working() const
    {
        const std::lock_guard<std::mutex> lock (mutex);
        return busy;
    }
    std::vector<Row> take (int& leftOut)
    {
        const std::lock_guard<std::mutex> lock (mutex);
        leftOut += std::exchange (others, 0);
        return std::exchange (found, {});
    }

private:
    void look (const juce::File& file, const juce::File& root)
    {
        Row r;
        r.source = file;
        r.root = root;
        try
        {
            factsOf (file, r.facts);
        }
        catch (const std::exception&)
        {
            r.facts = {};
        }
        const std::lock_guard<std::mutex> lock (mutex);
        found.push_back (std::move (r));
    }
    void work()
    {
        for (;;)
        {
            std::pair<juce::File, bool> item;
            {
                const std::lock_guard<std::mutex> lock (mutex);
                if (stop || queue.empty())
                {
                    busy = false;
                    return;
                }
                item = queue.front();
                queue.erase (queue.begin());
            }
            const auto& [file, subfolders] = item;
            if (! file.isDirectory())
            {
                if (SampleLibrary::isSampleFile (file) && file.existsAsFile())
                    look (file, {});
                else
                {
                    const std::lock_guard<std::mutex> lock (mutex);
                    ++others;
                }
                continue;
            }
            juce::Array<juce::File> files;
            for (const auto& entry : juce::RangedDirectoryIterator (file, subfolders, "*", juce::File::findFiles | juce::File::ignoreHiddenFiles, juce::File::FollowSymlinks::noCycles))
            {
                if (stop)
                    break;
                // ("._Kick.wav": what macOS keeps beside a file on other systems' drives, no sound in it)
                if (const auto f = entry.getFile(); SampleLibrary::isSampleFile (f) && ! f.getFileName().startsWith ("._"))
                    files.add (f);
            }
            std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFullPathName().compareNatural (b.getFullPathName()) < 0; });
            for (const auto& f : files)
            {
                if (stop)
                    break;
                look (f, file);
            }
        }
    }
    mutable std::mutex mutex;
    std::vector<std::pair<juce::File, bool>> queue;
    std::vector<Row> found;
    int others = 0;
    bool busy = false;
    std::atomic<bool> stop { false };
    std::thread thread;
};

// (the lowest one leaves the list 72 px, three of its rows: it fits on 1920x1080 at 200 %, where a taskbar and a title bar leave 452)
constexpr int fullWidth = 920, fullHeight = 660, lowestHeight = 450;

class Panel;

// The list, the choices and the work: they outlive the window while files are being converted
class Session final : private juce::Timer
{
public:
    explicit Session (AudioEngine* e) : engine (e)
    {
        settings = lastChoicesFile().existsAsFile() ? settingsFromText (lastChoicesFile().loadFileAsString().toStdString()) : Settings {};
        settings = fitted (settings, aac::available());
        presets = presetsFromText (presetsFile().loadFileAsString().toStdString());
    }
    ~Session() override { stopTimer(); }

    void add (const juce::Array<juce::File>& items)
    {
        leftOut = 0;
        finder.add (items, settings.subfolders);
        startTimerHz (12);
        update();
    }
    bool running() const { return batch != nullptr; }
    static bool toDo (const Row& r) { return r.state == State::waiting || r.state == State::failed || r.state == State::cancelled; }

    // Every file that isn't converted yet: new ones, and those that failed or were cancelled before
    void start()
    {
        if (batch != nullptr || std::none_of (rows.begin(), rows.end(), toDo))
            return;
        for (auto& r : rows)
            if (toDo (r))
            {
                r.state = State::waiting;
                r.progress = 0.0f;
                r.note.clear();
            }
        keepChoices();
        leftOut = 0;
        batch = std::make_unique<Batch> (rows, settings);
        batch->start();
        startTimerHz (12);
        update();
    }
    void cancel()
    {
        if (batch != nullptr)
            batch->cancel();
        update();
    }
    void change (const Settings& s)
    {
        if (s == settings || batch != nullptr)
            return;
        auto place = s; // (the same but for where the files go: finished ones are finished)
        place.besideSource = settings.besideSource;
        place.folder = settings.folder;
        place.keepFolders = settings.keepFolders;
        place.taken = settings.taken;
        place.subfolders = settings.subfolders;
        const auto open = std::any_of (rows.begin(), rows.end(), [] (const Row& r) { return r.state != State::done; });
        const auto onlySubfolders = [&] { auto t = settings; t.subfolders = s.subfolders; return t == s; }();
        if (! onlySubfolders)
            for (auto& r : rows)
                if (r.state != State::done || ! (place == settings) || ! open)
                {
                    r.state = State::waiting;
                    r.note.clear();
                }
        settings = s;
        tell();
    }
    void remove (const juce::SparseSet<int>& which)
    {
        if (batch != nullptr)
            return;
        std::vector<Row> kept;
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (! which.contains ((int) i))
                kept.push_back (std::move (rows[i]));
        rows = std::move (kept);
        paths.clear();
        for (const auto& r : rows)
            paths.insert (r.source.getFullPathName());
        leftOut = 0;
        tell();
    }
    void keepChoices() const { safewrite::replaceWithText (lastChoicesFile(), lynx::utf8text::toJuce (toText (settings))); }
    void setPresets (std::vector<Preset> list)
    {
        presets = std::move (list);
        safewrite::replaceWithText (presetsFile(), lynx::utf8text::toJuce (presetsToText (presets)));
    }
    bool update(); // true while there is something to wait for
    void tell();

    AudioEngine* engine;
    std::vector<Row> rows;
    Settings settings;
    std::vector<Preset> presets;
    int leftOut = 0; // files dropped last that are not audio
    juce::Component::SafePointer<juce::Component> panel;
    bool looking() const { return finder.working(); }

private:
    void timerCallback() override
    {
        if (! update())
            stopTimer();
    }
    void notifyDone() const;
    std::set<juce::String> paths; // of the rows
    Finder finder;
    std::unique_ptr<Batch> batch;
    std::uint64_t seen = 0;
};
std::unique_ptr<Session>& session()
{
    static std::unique_ptr<Session> s;
    return s;
}

// One of several choices that exclude each other: a round mark
class Choice final : public juce::ToggleButton
{
public:
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto alpha = isEnabled() ? 1.0f : 0.45f;
        const auto ring = juce::Rectangle<float> (4.0f, (float) getHeight() / 2.0f - 7.0f, 14.0f, 14.0f);
        g.setColour (theme::colour::bg0.withMultipliedAlpha (alpha));
        g.fillEllipse (ring);
        g.setColour ((over || getToggleState() ? theme::colour::textSecondary : theme::colour::borderStrong).withMultipliedAlpha (alpha));
        g.drawEllipse (ring.reduced (0.6f), 1.2f);
        if (getToggleState())
        {
            g.setColour (theme::colour::accent.withMultipliedAlpha (alpha));
            g.fillEllipse (ring.reduced (3.6f));
        }
        if (hasKeyboardFocus (false))
        {
            g.setColour (theme::colour::accent.withMultipliedAlpha (0.6f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 3.0f, 1.0f);
        }
        g.setColour (theme::colour::textPrimary.withMultipliedAlpha (alpha));
        g.setFont (bodyFont());
        g.drawText (getButtonText(), getLocalBounds().withTrimmedLeft (26), juce::Justification::centredLeft, true);
    }
};

class Panel final : public juce::Component,
                    public juce::FileDragAndDropTarget,
                    public ui::BrowserFileDropTarget, // (LYNX's own Browser drags in the same way)
                    private juce::ListBoxModel
{
public:
    explicit Panel (Session* s) : work (s)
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
        for (std::size_t i = 0; i < std::size (levels); ++i)
            level.addItem (levels[i].first == Level::peak ? tr ("Peak at {0} dB", { juce::String (levels[i].second) }) : loudnessText (levels[i].second), 2 + (int) i);
        combo (silenceLabel, tr ("Silence at the ends"), silence, { tr ("Keep") }, {}, "silence");
        for (std::size_t i = 0; i < std::size (trims); ++i)
            silence.addItem (tr ("Cut below {0} dB", { juce::String (trims[i]) }), 2 + (int) i);
        combo (fadeLabel, tr ("Fade in and out"), fade, { tr ("Off") }, {}, "fade");
        for (std::size_t i = 0; i < std::size (fades); ++i)
            fade.addItem (fades[i] < 1000 ? juce::String (fades[i]) + " ms" : juce::String (fades[i] / 1000) + " s", 2 + (int) i);

        settingsui::styleLabel (nameLabel, tr ("File name"));
        nameLabel.setBorderSize ({ 1, 0, 1, 5 });
        addAndMakeVisible (nameLabel);
        for (auto* e : { &name, &folder })
        {
            settingsui::styleEditor (*e);
            addAndMakeVisible (*e);
        }
        name.setComponentID ("convert.name");
        folder.setComponentID ("convert.folder");
        name.setTooltip (tr ("The new file's name. $name is the source file's name; the ... button lists the other wildcards"));
        button (wildcards, "...", tr ("Insert a wildcard at the cursor"), "wildcards");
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
        setSize (fullWidth, fullHeight);
        connect();
    }
    ~Panel() override
    {
        auto* w = work;
        letGo();
        if (w != nullptr && ! w->running() && session().get() == w) // (a list that is done with goes with its window)
            juce::MessageManager::callAsync ([w] {
                if (session().get() == w && ! w->running() && w->panel == nullptr)
                    session().reset();
            });
    }
    // The session goes on without this window, or before it (LYNX quits with the window open): nothing here uses it afterwards
    void letGo()
    {
        if (work == nullptr)
            return;
        if (std::exchange (playing, false) && work->engine != nullptr)
            work->engine->previewFile ({});
        work->panel = nullptr;
        work->keepChoices();
        work = nullptr;
    }

    // the session's list and choices as they are now; `choicesToo`: not only the rows' progress
    void showSession (bool choicesToo)
    {
        const auto before = rows.size();
        rows = work->rows;
        const auto wasRunning = std::exchange (running, work->running());
        if (choicesToo || wasRunning != running)
        {
            settings = work->settings;
            refresh();
            resized();
        }
        else
            refreshState();
        if (rows.size() != before)
            list.updateContent();
        list.repaint();
        repaint();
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
        // round 193c (Q36): the rows' own width (without the list's scroll bar when it shows), as paintListBoxItem lays them
        // out: with the full width the headings stood 4-6 px right of their columns' texts
        const auto c = columns (list.getVisibleRowWidth());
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
        {
            auto l = line (b);
            nameLabel.setBounds (l.removeFromLeft (wb));
            wildcards.setBounds (l.removeFromRight (30));
            l.removeFromRight (4);
            name.setBounds (l);
        }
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
    void filesDropped (const juce::StringArray& paths, int, int) override
    {
        setDropping (false);
        juce::Array<juce::File> files;
        for (const auto& p : paths)
            files.add (juce::File (p));
        if (work != nullptr && ! running)
            work->add (files);
    }
    void startNow() { startWork(); }

private:
    static constexpr int rowHeight = 24, rowStep = 29;
    static constexpr std::pair<Level, int> levels[] { { Level::peak, 0 }, { Level::peak, -1 }, { Level::peak, -3 }, { Level::loudness, -14 }, { Level::loudness, -16 }, { Level::loudness, -23 } };
    static constexpr int trims[] { -80, -60, -40 }, fades[] { 5, 20, 100, 1000, 3000 };

    // --- what the controls do ----------------------------------------------------------------------------------------
    void connect()
    {
        addFiles.onClick = [this] { choose (true); };
        addFolder.onClick = [this] { choose (false); };
        remove.onClick = [this] { removeSelected(); };
        clear.onClick = [this] {
            juce::SparseSet<int> all;
            all.addRange ({ 0, (int) rows.size() });
            if (work != nullptr)
                work->remove (all);
            list.deselectAllRows();
        };
        for (auto* b : { &format, &quality, &rate, &channels, &dither, &taken, &level, &silence, &fade })
            b->onChange = [this] { readControls(); };
        for (juce::ToggleButton* t : { &subfolders, (juce::ToggleButton*) &beside, (juce::ToggleButton*) &inFolder, &keepFolders, &details })
            t->onClick = [this] { readControls(); };
        for (auto* e : { &name, &folder })
            e->onTextChange = [this] { readControls(); };
        presets.onChange = [this] {
            if (const auto i = presets.getSelectedId() - 1; work != nullptr && i >= 0 && i < (int) work->presets.size())
            {
                chosenPreset = work->presets[(std::size_t) i].name;
                work->change (fitted (work->presets[(std::size_t) i].settings, aac::available()));
                refreshState();
            }
        };
        savePreset.onClick = [this] { askPresetName(); };
        deletePreset.onClick = [this] {
            if (work == nullptr || chosenPreset.empty())
                return;
            work->setPresets (withoutPreset (work->presets, std::exchange (chosenPreset, {})));
            refresh();
        };
        chooseFolder.onClick = [this] { chooseTarget (false); };
        wildcards.onClick = [this] { showWildcards(); };
        go.onClick = [this] { startWork(); };
        cancel.onClick = [this] {
            if (work != nullptr)
                work->cancel();
        };
        openFolder.onClick = [this] {
            for (const auto& r : rows)
                if (r.state == State::done)
                {
                    r.written.revealToUser();
                    return;
                }
        };
    }
    void readControls()
    {
        using F = exportopts::Format;
        auto s = settings;
        auto& o = s.out;
        const auto oldFormat = o.format;
        o.format = (F) (format.getSelectedId() - 1);
        const auto q = quality.getSelectedId();
        const auto pcm = [] (F f) { return f == F::wav || f == F::flac || f == F::aiff; };
        if (oldFormat == o.format && q > 0) // (another format brings its own list of qualities)
        {
            if (pcm (o.format))
                s.bits = q == 1 ? 0 : q;
            else if (o.format == F::mp3)
            {
                o.mp3Vbr = q >= 1000 ? q - 1000 : -1;
                if (q < 1000)
                    o.mp3Kbps = q;
            }
            else
                (o.format == F::ogg ? o.oggKbps : o.aacKbps) = q;
        }
        const auto r = rate.getSelectedId();
        s.rate = r <= 1 ? 0 : (int) exportopts::sampleRates()[(std::size_t) r - 2];
        s.channels = channels.getSelectedId() - 1;
        o.dither = (exportopts::DitherMode) (dither.getSelectedId() - 1);
        s.besideSource = beside.getToggleState();
        s.folder = folder.getText().trimStart().toStdString();
        s.keepFolders = keepFolders.getToggleState();
        s.subfolders = subfolders.getToggleState();
        s.name = name.getText().toStdString();
        s.taken = taken.getSelectedId() == 2 ? Taken::skip : Taken::number;
        // (a preset's or an older file's own value without an entry here stays until another one is chosen)
        if (const auto i = level.getSelectedId(); i == 1)
            s.level = Level::off;
        else if (i > 1)
        {
            s.level = levels[i - 2].first;
            s.levelDb = levels[i - 2].second;
        }
        if (const auto i = silence.getSelectedId(); i > 0)
            s.trimDb = i == 1 ? 0.0 : trims[i - 2];
        if (const auto i = fade.getSelectedId(); i > 0)
            s.fadeMs = i == 1 ? 0.0 : fades[i - 2];
        s.details = details.getToggleState();
        const auto typed = s.name;
        s = fitted (s, aac::available());
        if (s == settings)
            return;
        settings = s;
        if (work == nullptr)
            refresh();
        else
            work->change (s);
        if (typed.empty()) // (an emptied field stays empty while a name is typed; it counts as $name)
            name.setText ({}, false);
    }
    void choose (bool files)
    {
        chooser = ui::makeFileChooser (files ? tr ("Choose audio files") : tr ("Choose a folder with audio files"), lastPlace(), files ? library.wildcard() : juce::String());
        const auto flags = juce::FileBrowserComponent::openMode
                           | (files ? juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems : juce::FileBrowserComponent::canSelectDirectories);
        ui::launchChooser (chooser, flags, [safe = juce::Component::SafePointer<Panel> (this)] (const juce::FileChooser& c) {
            if (safe != nullptr && safe->work != nullptr && ! c.getResults().isEmpty())
                safe->work->add (c.getResults());
        });
    }
    juce::File lastPlace() const { return rows.empty() ? juce::File::getSpecialLocation (juce::File::userMusicDirectory) : rows.back().source.getParentDirectory(); }
    void chooseTarget (bool thenStart)
    {
        const auto typed = lynx::utf8text::toJuce (settings.folder);
        const auto from = juce::File::isAbsolutePath (typed) && juce::File (typed).isDirectory() ? juce::File (typed) : lastPlace();
        chooser = ui::makeFileChooser (tr ("Choose the folder for the new files"), from);
        ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                           [safe = juce::Component::SafePointer<Panel> (this), thenStart] (const juce::FileChooser& c) {
                               if (safe == nullptr || c.getResult() == juce::File())
                                   return;
                               safe->folder.setText (c.getResult().getFullPathName(), false);
                               safe->readControls();
                               if (thenStart)
                                   safe->startWork();
                           });
    }
    void startWork()
    {
        if (work == nullptr || running)
            return;
        if (! settings.besideSource && ! juce::File::isAbsolutePath (lynx::utf8text::toJuce (settings.folder)))
        {
            chooseTarget (true); // (no folder yet: asked for now)
            return;
        }
        work->start();
    }
    void removeSelected()
    {
        if (work == nullptr || running)
            return;
        const auto which = list.getSelectedRows();
        list.deselectAllRows();
        work->remove (which);
    }
    void askPresetName()
    {
        auto* w = new juce::AlertWindow (tr ("Save preset"), tr ("A name for these choices (an existing name is replaced)"), juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", lynx::utf8text::toJuce (chosenPreset));
        w->addButton (tr ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, safe = juce::Component::SafePointer<Panel> (this)] (int result) {
                                if (result == 1 && safe != nullptr)
                                    safe->keepPreset (w->getTextEditorContents ("name").toStdString());
                            }),
                            true);
    }

public:
    void keepPreset (const std::string& typed)
    {
        const auto kept = exportopts::cleanPresetName (typed);
        if (kept.empty() || work == nullptr)
            return;
        work->setPresets (withPreset (work->presets, { kept, settings }));
        chosenPreset = kept;
        refresh();
    }

private:
    // the words the name understands: the converter's own, then the Export window's that don't need a project
    static std::vector<exportnaming::Wildcard> wildcardList()
    {
        std::vector<exportnaming::Wildcard> all (std::begin (ownWildcards), std::end (ownWildcards));
        for (const auto& w : exportnaming::wildcards)
            if (const auto& no = projectWildcards(); std::find (no.begin(), no.end(), w.token) == no.end())
                all.push_back (w);
        return all;
    }
    void showWildcards()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (tr ("Wildcards"));
        for (const auto& w : wildcardList())
        {
            const auto token = juce::String (std::string (w.token));
            menu.addItem (token + "   " + tr (juce::String (std::string (w.meaning))), [safe = juce::Component::SafePointer<Panel> (this), token] {
                if (safe == nullptr)
                    return;
                safe->name.insertTextAtCaret (token);
                safe->readControls();
            });
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&wildcards));
    }

    // --- the list's clicks: a finished file plays, as a click on a sample in the Browser does
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            rowMenu (row);
        else if (! e.mods.isAnyModifierKeyDown())
            play (row);
    }
    void backgroundClicked (const juce::MouseEvent&) override { list.deselectAllRows(); }
    void returnKeyPressed (int row) override { play (row); }
    void deleteKeyPressed (int) override { removeSelected(); }
    void selectedRowsChanged (int) override { refreshState(); }
    bool play (int row)
    {
        if (row < 0 || row >= (int) rows.size() || rows[(std::size_t) row].state != State::done || work == nullptr || work->engine == nullptr)
            return false;
        work->engine->previewFile (rows[(std::size_t) row].written, 0.0, work->engine->isFullSamplePreview());
        playing = true;
        return true;
    }
    void rowMenu (int row)
    {
        if (row < 0 || row >= (int) rows.size())
            return;
        const auto r = rows[(std::size_t) row];
        const auto done = r.state == State::done;
        juce::PopupMenu menu;
        menu.addSectionHeader (done ? r.target : r.source.getFileName());
        const juce::Component::SafePointer<Panel> safe (this);
        menu.addItem (tr ("Play"), done, false, [safe, row] {
            if (safe != nullptr)
                safe->play (row);
        });
        menu.addItem (tr ("Show in folder"), done, false, [f = r.written] { f.revealToUser(); });
        menu.addItem (tr ("Show the source file"), [f = r.source] { f.revealToUser(); });
        menu.addSeparator();
        menu.addItem (tr ("Remove from the list"), ! running, false, [safe] {
            if (safe != nullptr)
                safe->removeSelected();
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }
    juce::String getNameForRow (int row) override
    {
        if (row < 0 || row >= (int) rows.size())
            return {};
        const auto& r = rows[(std::size_t) row];
        return r.source.getFileName() + ", " + stateText (r, row);
    }
    juce::String getTooltipForRow (int row) override
    {
        if (row < 0 || row >= (int) rows.size())
            return {};
        const auto& r = rows[(std::size_t) row];
        return r.source.getFullPathName() + "\n" + (r.state == State::done ? r.written.getFullPathName() + (r.note.isNotEmpty() ? "\n" + tr (r.note) : juce::String()) : stateText (r, row));
    }
    juce::String stateText (const Row& r, int index) const
    {
        switch (r.state)
        {
            case State::waiting: return newFileText (r, index);
            case State::running: return juce::String (juce::roundToInt (r.progress * 100.0f)) + " %";
            case State::done: return r.target + differences (r, settings) + (r.note.isNotEmpty() ? "  (" + tr (r.note) + ")" : juce::String());
            case State::cancelled: return tr ("Cancelled");
            case State::skipped:
            case State::failed: break;
        }
        return tr (r.note);
    }
    // a waiting file's new name, with what the format makes of it
    juce::String newFileText (const Row& r, int index) const
    {
        return plannedFile (r, index, (int) rows.size(), settings, juce::Time::getCurrentTime()).getFileName() + differences (r, settings);
    }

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
        const auto pick = [quiet] (juce::ComboBox& box, bool off, auto&& list_, auto&& same) {
            auto id = off ? 1 : 0;
            for (std::size_t i = 0; ! off && i < std::size (list_); ++i)
                if (same (list_[i]))
                    id = 2 + (int) i;
            box.setSelectedId (id, quiet);
        };
        pick (level, settings.level == Level::off, levels, [this] (const auto& l) { return l.first == settings.level && std::abs (l.second - settings.levelDb) < 0.01; });
        pick (silence, ! (settings.trimDb < 0.0), trims, [this] (int t) { return std::abs (t - settings.trimDb) < 0.01; });
        pick (fade, ! (settings.fadeMs > 0.0), fades, [this] (int f) { return std::abs (f - settings.fadeMs) < 0.01; });
        level.setTextWhenNothingSelected (settings.level == Level::loudness ? loudnessText (settings.levelDb) : tr ("Peak at {0} dB", { juce::String (settings.levelDb) }));
        silence.setTextWhenNothingSelected (tr ("Cut below {0} dB", { juce::String (settings.trimDb) }));
        fade.setTextWhenNothingSelected (juce::String (settings.fadeMs) + " ms");
        details.setToggleState (settings.details, quiet);

        presets.clear (quiet);
        auto chosen = 0;
        if (work != nullptr)
            for (std::size_t i = 0; i < work->presets.size(); ++i)
            {
                presets.addItem (lynx::utf8text::toJuce (work->presets[i].name), (int) i + 1);
                if (work->presets[i].name == chosenPreset && fitted (work->presets[i].settings, aac::available()) == settings) // (other choices since: none is chosen)
                    chosen = (int) i + 1;
            }
        presets.setSelectedId (chosen, quiet);

        if (running) // (the choices were taken when the work began)
            for (juce::Component* c : { (juce::Component*) &format, (juce::Component*) &quality, (juce::Component*) &rate, (juce::Component*) &channels, (juce::Component*) &dither, (juce::Component*) &beside,
                                        (juce::Component*) &inFolder, (juce::Component*) &folder, (juce::Component*) &chooseFolder, (juce::Component*) &keepFolders, (juce::Component*) &name,
                                        (juce::Component*) &taken, (juce::Component*) &level, (juce::Component*) &silence, (juce::Component*) &fade, (juce::Component*) &details })
                c->setEnabled (false);
        else
            for (juce::Component* c : { (juce::Component*) &format, (juce::Component*) &quality, (juce::Component*) &rate, (juce::Component*) &channels, (juce::Component*) &beside, (juce::Component*) &inFolder,
                                        (juce::Component*) &name, (juce::Component*) &taken, (juce::Component*) &level, (juce::Component*) &silence, (juce::Component*) &fade, (juce::Component*) &details })
                c->setEnabled (true);
        wildcards.setEnabled (! running);
        for (auto* e : { &name, &folder }) // (a text field shows no difference by itself)
        {
            e->applyColourToAllText (e->isEnabled() ? theme::colour::textPrimary : theme::colour::textDisabled);
            e->setColour (juce::TextEditor::textColourId, e->isEnabled() ? theme::colour::textPrimary : theme::colour::textDisabled);
        }
        refreshState();
    }

    // the buttons and the line at the foot: what changes while files are converted
    void refreshState()
    {
        const auto quiet = juce::dontSendNotification;
        const auto any = ! rows.empty(), finishedAll = over();
        const auto open = (int) std::count_if (rows.begin(), rows.end(), Session::toDo);
        const auto done = (int) std::count_if (rows.begin(), rows.end(), [] (const Row& r) { return r.state == State::done; });
        for (juce::Component* c : { (juce::Component*) &addFiles, (juce::Component*) &addFolder, (juce::Component*) &subfolders, (juce::Component*) &presets, (juce::Component*) &savePreset })
            c->setEnabled (! running);
        clear.setEnabled (any && ! running);
        remove.setEnabled (any && ! running && list.getNumSelectedRows() > 0);
        deletePreset.setEnabled (! running && presets.getSelectedId() > 0);
        cancel.setVisible (running);
        openFolder.setVisible (! running && done > 0);
        go.setEnabled (! running && open > 0);
        go.setTooltip (finishedAll && open > 0 ? tr ("Tries the files again that were not converted") : juce::String());
        go.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        go.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);

        juce::String s;
        if (running || finishedAll)
        {
            s = tr ("{0} of {1} files", { juce::String (finished()), juce::String ((int) rows.size()) });
            if (const auto bad = std::count_if (rows.begin(), rows.end(), [] (const Row& r) { return r.state == State::failed; }); bad > 0)
                s << "  |  " << tr ("{0} not converted", { juce::String ((int) bad) });
            if (finishedAll && open > 0)
                s << "  |  " << tr ("Convert tries them again");
        }
        else if (any)
        {
            auto seconds = 0.0;
            for (const auto& r : rows)
                seconds += r.facts.seconds;
            s = tr ("Files: {0}", { juce::String ((int) rows.size()) }) + "  |  " + juce::String (exportopts::formatDuration (seconds));
        }
        if (work != nullptr && work->looking())
            s = tr ("Looking for audio files...") + (any ? "  |  " + s : juce::String());
        else if (work != nullptr && work->leftOut > 0)
            s << (any ? "  |  " : "") << tr ("{0} left out: not audio LYNX SHARE reads", { juce::String (work->leftOut) });
        if (status.getText() != s)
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
        g.drawText (describe (r), cell (1), juce::Justification::centredLeft, true);

        auto last = cell (2);
        g.setFont (bodyFont());
        switch (r.state)
        {
            case State::waiting:
                g.setColour (theme::colour::textSecondary);
                g.drawText (newFileText (r, index), last, juce::Justification::centredLeft, true);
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
                g.drawText (stateText (r, index), last, juce::Justification::centredLeft, true);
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
                g.drawText (sentence (tr (r.note)), last, juce::Justification::centredLeft, true);
                break;
        }
    }

    Session* work = nullptr; // (outlives the panel; none in the pictures)
    std::vector<Row> rows;
    Settings settings;
    std::string chosenPreset;
    bool running = false, dropping = false, playing = false;
    SampleLibrary library; // (its file types)
    std::shared_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> head, bar;
    std::vector<int> dividers;
    int dividerTop = 0, dividerBottom = 0, footerTop = 0;

    juce::TextButton addFiles, addFolder, remove, clear, savePreset, deletePreset, chooseFolder, wildcards, go, cancel, openFolder;
    juce::ToggleButton subfolders, keepFolders, details;
    Choice beside, inFolder;
    juce::Label presetLabel, formatLabel, qualityLabel, rateLabel, channelsLabel, ditherLabel, nameLabel, takenLabel, levelLabel, silenceLabel, fadeLabel;
    juce::Label formatTitle, placeTitle, soundTitle, status;
    juce::ComboBox presets, format, quality, rate, channels, dither, taken, level, silence, fade;
    juce::TextEditor name, folder;
    juce::ListBox list;
};

void Session::tell()
{
    if (auto* p = dynamic_cast<Panel*> (panel.getComponent()))
        p->showSession (true);
}

bool Session::update()
{
    auto changed = false;
    const auto searching = finder.working(); // (asked first: what it finds after this is taken next time)
    auto left = 0;
    for (auto& r : finder.take (left))
        if (paths.insert (r.source.getFullPathName()).second)
        {
            rows.push_back (std::move (r));
            changed = true;
        }
    leftOut += left;
    if (batch != nullptr)
    {
        const auto over = ! batch->running();
        if (const auto now = batch->changes(); now != seen || over)
        {
            seen = now;
            // (files that were found meanwhile stay at the end)
            auto work = batch->rows();
            std::move (work.begin(), work.end(), rows.begin());
            changed = true;
        }
        if (over)
        {
            batch.reset();
            if (panel == nullptr || ! panel->isShowing())
                notifyDone();
        }
    }
    if (auto* p = dynamic_cast<Panel*> (panel.getComponent()); p != nullptr && (changed || left > 0 || ! searching))
        p->showSession (false);
    return searching || batch != nullptr;
}

void Session::notifyDone() const
{
    const auto count = [this] (State s) { return (int) std::count_if (rows.begin(), rows.end(), [s] (const Row& r) { return r.state == s; }); };
    const auto done = count (State::done), bad = count (State::failed);
    ui::Notice n;
    n.kind = bad > 0 ? ui::Notice::Kind::problem : ui::Notice::Kind::done;
    n.id = "convert.done";
    n.text = tr ("{0} of {1} files converted", { juce::String (done), juce::String ((int) rows.size()) });
    if (bad > 0)
        n.detail = tr ("{0} not converted", { juce::String (bad) });
    n.actionText = tr ("Show the list");
    n.action = [] {
        if (auto* s = session().get(); s != nullptr && s->engine != nullptr)
            open (*s->engine);
    };
    ui::notify (std::move (n));
}
} // namespace

std::unique_ptr<juce::Component> makeForShot (const std::vector<Row>& rows, const Settings& settings, bool running)
{
    auto panel = std::make_unique<Panel> (nullptr);
    panel->show (rows, settings, running);
    return panel;
}

std::unique_ptr<juce::Component> makePanel (AudioEngine* engine)
{
    if (session() == nullptr)
        session() = std::make_unique<Session> (engine);
    session()->engine = engine;
    auto panel = std::make_unique<Panel> (session().get());
    session()->panel = panel.get();
    panel->showSession (true);
    return panel;
}

int contentHeight (int available) { return juce::jlimit (lowestHeight, fullHeight, available); }

void open (AudioEngine& engine, const juce::Array<juce::File>& items)
{
    if (auto* w = findToolWindow (windowKey); w != nullptr && session() != nullptr && session()->panel != nullptr)
        w->toFront (true);
    else
    {
        auto panel = makePanel (&engine);
        auto* content = panel.get();
        content->setSize (fullWidth, contentHeight (contentHeightOnScreen()));
        if (auto* window = openToolWindow (std::move (panel), tr ("Convert audio files"), windowKey, true)) // (never smaller than its choices need)
            window->setResizeLimits (fullWidth + window->getWidth() - content->getWidth(), lowestHeight + window->getHeight() - content->getHeight(), 8192, 8192);
    }
    if (! items.isEmpty()) // (while others are converted: they wait at the end of the list for the next Convert)
        session()->add (items);
}

void shutdown()
{
    if (session() != nullptr)
        if (auto* open = dynamic_cast<Panel*> (session()->panel.getComponent()))
            open->letGo();
    session().reset();
}

bool updateForCheck() { return session() != nullptr && session()->update(); }
std::vector<Row> rowsForCheck() { return session() != nullptr ? session()->rows : std::vector<Row>(); }
Settings settingsForCheck() { return session() != nullptr ? session()->settings : Settings(); }
} // namespace lynx::convertui
