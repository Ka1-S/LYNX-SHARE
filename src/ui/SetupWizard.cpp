#include "ui/SetupWizard.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"

#include <array>
#include <utility> // round 190yv: std::exchange

#include <juce_audio_utils/juce_audio_utils.h>

#include "core/AutoScanPolicy.h"
#include "core/LayoutStyle.h"
#include "engine/AudioEngine.h"
#include "ui/AudioCheck.h"
#include "engine/FlStudio.h"
#include "ui/FileChoosers.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/Updater.h"
#include "platform/Paths.h"
#include "platform/FileTypes.h"

namespace lynx
{
namespace mixerinput
{
extern std::function<void()> openAudioSettings; // (ui/MixerComponent.h: Settings › Audio, set by the main window)
}

namespace
{
bool afterWelcomeCard = false; // round 190yv (ac1f8a): setupWizardAfterWelcomeCard, used by the next wizard made
std::optional<PluginHost::ScanState> shotScanState; // issue #529 (round 191c): setupWizardScanStateForShots

juce::File setupFile()
{
    return PluginHost::settingsFolder().getChildFile ("setup-done.txt");
}

juce::File scanAtStartFile()
{
    return PluginHost::settingsFolder().getChildFile ("scan-at-start.txt");
}

class SectionLabel final : public juce::Label
{
public:
    explicit SectionLabel (const juce::String& text)
    {
        setText (text, juce::dontSendNotification);
        setFont (theme::font (theme::type::title, true));
        setColour (juce::Label::textColourId, theme::colour::textPrimary);
    }
};

// round 190jp (design190ia SG-24): a workflow choice's name in bold body text over its smaller description (the name
// was drawn smaller than the text under it)
class RadioChoice final : public juce::ToggleButton
{
public:
    explicit RadioChoice (const juce::String& text) : juce::ToggleButton (text) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto tick = juce::jmin (16.0f, (float) getHeight() - 4.0f);
        getLookAndFeel().drawTickBox (g, *this, 2.0f, ((float) getHeight() - tick) * 0.5f, tick, tick, getToggleState(), isEnabled(), over, down);
        g.setColour (theme::colour::textPrimary.withMultipliedAlpha (isEnabled() ? 1.0f : theme::colour::disabledAlpha));
        g.setFont (theme::font (theme::type::body, true));
        g.drawFittedText (getButtonText(), getLocalBounds().withTrimmedLeft (juce::roundToInt (tick) + 8), juce::Justification::centredLeft, 1, 1.0f);
    }
};

class SetupWizard final : public juce::Component,
                          private juce::ListBoxModel,
                          private juce::ComponentListener,
                          private juce::AsyncUpdater,
                          private juce::Timer
{
public:
    SetupWizard (AudioEngine& e, std::function<void (const juce::String&)> language, std::function<void()> close, int style = 0,
                 std::function<void (int)> styleChosen = {})
        : engine (e),
          onLanguage (std::move (language)),
          onClose (std::move (close)),
          onLayoutStyle (std::move (styleChosen)),
          initialStyle (juce::jlimit (0, layoutstyle::count - 1, style)),
          devices (e.getDeviceManager(), 0, 0, 2, 2, false, false, true, true)
    {
        auto& host = engine.getPluginHost();
        cardAsked = std::exchange (afterWelcomeCard, false); // round 190yv (ac1f8a)

        title.setText (tr ("Welcome to LYNX SHARE"), juce::dontSendNotification);
        title.setFont (theme::font (theme::type::display, true));
        title.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        intro.setText (tr ("A few things to get started. Everything here can be changed later (Options > Setup wizard)."),
                       juce::dontSendNotification);
        intro.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        intro.setJustificationType (juce::Justification::topLeft);
        intro.setMinimumHorizontalScale (1.0f);
        languageLabel.setFont (theme::font (theme::type::body)); // (as the device selector's row labels beside it)
        languageLabel.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        languageLabel.setJustificationType (juce::Justification::centredRight);
        for (auto* c : std::initializer_list<juce::Component*> { &title, &intro, &languageLabel, &languageBox, &audioLabel, &devices, &flLabel,
                                                                 &flStatus, &foldersLabel, &folders, &addFolder, &removeFolder, &resetFolders,
                                                                 &scanNow, &progressBar, &scanStatus, &scanAtStart, &workflowLabel, &workflowIntro })
            body.addAndMakeVisible (c);
        // round 190hw: one line on what the three styles are for, above the choices
        workflowIntro.setText (tr ("Three layouts in one program. Switch any time in View › Layout: the project stays the same, only the windows change."), juce::dontSendNotification);
        workflowIntro.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        workflowIntro.setJustificationType (juce::Justification::topLeft);
        workflowIntro.setMinimumHorizontalScale (1.0f);
        // round 184a S17: the three layout styles, the current one (Pattern workflow on a first start) selected
        for (int i = 0; i < layoutstyle::count; ++i)
        {
            auto& choice = styleChoices[(std::size_t) i];
            choice.setRadioGroupId (184017);
            choice.getProperties().set ("lynxRadio", true); // drawn as a radio dot (Theme.cpp drawTickBox)
            choice.setToggleState (i == initialStyle, juce::dontSendNotification);
            body.addAndMakeVisible (choice);
            auto& note = styleNotes[(std::size_t) i];
            // the Settings page's explanation starts with the style's name ("Simple workflow: BandLab's..."); here the
            // name is the button just above it, so the line keeps only what follows the colon
            auto text = note.getText();
            for (const auto* colon : { ":", "\xef\xbc\x9a" }) // (an ASCII or a full-width colon, as the translations use)
                if (const auto at = text.indexOf (lynx::utf8text::toJuce (colon)); at > 0 && at < 40)
                {
                    text = text.substring (at + lynx::utf8text::toJuce (colon).length()).trim();
                    text = text.substring (0, 1).toUpperCase() + text.substring (1);
                    break;
                }
            note.setText (text, juce::dontSendNotification);
            note.setColour (juce::Label::textColourId, theme::colour::textSecondary);
            note.setFont (theme::font (theme::type::small)); // (round 190jp, SG-24: under the bold name, a step smaller)
            note.setJustificationType (juce::Justification::topLeft);
            note.setMinimumHorizontalScale (1.0f);
            note.setBorderSize (juce::BorderSize<int> (0, 26, 0, 0)); // under the name, past the radio dot
            body.addAndMakeVisible (note);
        }
        // the Linux AppImage (round 161): an applications-menu entry and the .lynx file type, on by default
        body.addChildComponent (menuEntry);
        menuEntry.setVisible (runningAsAppImage() && ! appImageInMenuByManager()); // (issue #278: a manager has it in the menu)
        menuEntry.setToggleState (true, juce::dontSendNotification);
        // issue #233 (round 190ns): the one connection LYNX makes by itself, chosen here before it ever runs (the
        // automatic check waits for this wizard: updater::startAutomaticCheck)
        for (auto* c : std::initializer_list<juce::Component*> { &updatesLabel, &checkUpdates, &updatesNote })
            body.addChildComponent (c);
        for (auto* c : std::initializer_list<juce::Component*> { &updatesLabel, &checkUpdates, &updatesNote })
            c->setVisible (updater::offered()); // (not the Store build: the Store updates it)
        checkUpdates.setToggleState (updater::automatic(), juce::dontSendNotification);
        updatesNote.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        updatesNote.setJustificationType (juce::Justification::topLeft);
        updatesNote.setMinimumHorizontalScale (1.0f);
        // round 190yv (ac1f8a): after the welcome card ("More setup"), its questions (language, layout) are not asked again
        if (cardAsked)
        {
            title.setText (tr ("More setup"), juce::dontSendNotification);
            intro.setText (tr ("The audio driver, plugin folders and updates. Change the language and the layout in Settings › General."),
                           juce::dontSendNotification);
            for (auto* c : std::initializer_list<juce::Component*> { &languageLabel, &languageBox, &workflowLabel, &workflowIntro })
                c->setVisible (false);
            for (int i = 0; i < layoutstyle::count; ++i)
            {
                styleChoices[(std::size_t) i].setVisible (false);
                styleNotes[(std::size_t) i].setVisible (false);
            }
        }
        // round 190yv (ac1f8a): no audio device opened: a next step instead of a dead end (shown by updateNoDevice)
        for (auto* c : std::initializer_list<juce::Component*> { &noDeviceNote, &audioSettings, &withoutAudio })
            body.addChildComponent (c);
        noDeviceNote.setColour (juce::Label::textColourId, theme::colour::warning);
        noDeviceNote.setJustificationType (juce::Justification::topLeft);
        noDeviceNote.setMinimumHorizontalScale (1.0f);
        audioSettings.setComponentID ("setup.audioSettings");
        withoutAudio.setComponentID ("setup.withoutAudio");
        audioSettings.onClick = [] {
            if (mixerinput::openAudioSettings)
                mixerinput::openAudioSettings();
        };
        audioSettings.setTooltip (tr ("Opens Settings › Audio: the driver, the device and its buffer"));
        withoutAudio.setTooltip (tr ("Finishes the setup now. Choose a device later in Settings › Audio."));
        withoutAudio.onClick = [this] { finishSetup(); };
        updateNoDevice (false);
        viewport.setViewedComponent (&body, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (10);
        addAndMakeVisible (viewport);
        addAndMakeVisible (skip);
        addAndMakeVisible (finish);
        devices.addComponentListener (this);
        // round 190gh (B23): the test tone with a meter, and other devices to try when nothing is heard
        audioCheck = makeAudioCheckPanel (engine, persistentDevices, [this] { triggerAsyncUpdate(); });
        body.addAndMakeVisible (*audioCheck);
        // language
        int id = 1;
        for (const auto& l : i18n::languages())
        {
            languageBox.addItem (lynx::utf8text::toJuce (l.nativeName), id);
            if (i18n::current() == l.id)
                languageBox.setSelectedId (id, juce::dontSendNotification);
            ++id;
        }

        // FL Studio
        const auto fl = findFlStudio();
        if (fl.found())
        {
            const auto& db = host.flPluginDatabase();
            if (db.empty())
                flStatus.setText (tr ("{0} found (its plugin database lists no third-party plugins yet). .flp projects find their "
                                      "samples in FL Studio's folders; their plugins are found by scanning.", { fl.name() }),
                                  juce::dontSendNotification);
            else
                flStatus.setText (tr ("{0} found. Its plugin database lists {1} plugin file(s); .flp projects use the same plugin files FL Studio uses, "
                                      "and their samples are looked for in FL Studio's folders.",
                                      { fl.name(), juce::String ((int) db.entries().size()) }),
                                  juce::dontSendNotification);
        }
        else
            flStatus.setText (tr ("FL Studio isn't on this PC: .flp projects still open, and a plugin scan finds their plugins."),
                              juce::dontSendNotification);
        flStatus.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        flStatus.setMinimumHorizontalScale (1.0f);
        flStatus.setJustificationType (juce::Justification::topLeft);

        // plugin folders, pre-filled with the standard ones and FL Studio's
        const auto current = host.pluginFolders();
        for (int i = 0; i < current.getNumPaths(); ++i)
            folderList.add (current[i].getFullPathName());
        folders.setModel (this);
        folders.setRowHeight (22);
        folders.setColour (juce::ListBox::backgroundColourId, theme::colour::bg0);
        addFolder.onClick = [this] { chooseFolder(); };
        removeFolder.onClick = [this] {
            if (const auto row = folders.getSelectedRow(); row >= 0)
            {
                folderList.remove (row);
                folders.updateContent();
                folders.repaint();
            }
        };
        resetFolders.onClick = [this] {
            const auto suggested = engine.getPluginHost().suggestedFolders();
            folderList.clear();
            for (int i = 0; i < suggested.getNumPaths(); ++i)
                folderList.add (suggested[i].getFullPathName());
            folders.updateContent();
            folders.repaint();
        };

        // scan
        scanNow.onClick = [this] {
            saveFolders();
            engine.getPluginHost().startBackgroundScan();
            scanStarted = true;
        };
        scanAtStart.setToggleState (backgroundScanAtStart(), juce::dontSendNotification);
        scanStatus.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        scanStatus.setJustificationType (juce::Justification::topLeft);
        scanStatus.setMinimumHorizontalScale (1.0f);
        progressBar.setColour (juce::ProgressBar::foregroundColourId, theme::colour::accent);
        progressBar.setPercentageDisplay (false);

        skip.onClick = [this] { skipSetup(); };
        finish.onClick = [this] { finishSetup(); };
        finish.setColour (juce::TextButton::buttonColourId, theme::colour::accent);

        updateScanStatus();
        startTimerHz (10);
        setSize (680, getIdealHeight (680));
    }

    ~SetupWizard() override
    {
        cancelPendingUpdate();
        devices.removeComponentListener (this);
        folders.setModel (nullptr);
    }

    // Runs when the content's natural height changed by itself (the device selector grew or shrank).
    std::function<void()> onIdealHeightChanged;

    // The height that shows everything without scrolling at this width.
    int getIdealHeight (int width)
    {
        return layoutBody (width) + footerHeight;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        g.setColour (theme::colour::bg0);
        g.fillRect (0, getHeight() - footerHeight, getWidth(), 1);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto footer = r.removeFromBottom (footerHeight).reduced (20, 10);
        finish.setBounds (footer.removeFromRight (120));
        footer.removeFromRight (10);
        skip.setBounds (footer.removeFromRight (120));

        viewport.setBounds (r);
        auto width = r.getWidth();
        auto height = layoutBody (width);
        if (height > r.getHeight()) // a scroll bar: lay out again beside it
        {
            width -= viewport.getScrollBarThickness();
            height = layoutBody (width);
        }
        body.setSize (width, height);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            skipSetup();
            return true;
        }
        return false;
    }

    void skipSetup()
    {
        markSetupWizardDone(); // the wizard doesn't come back by itself
        if (onClose)
            onClose();
    }

private:
    static constexpr int footerHeight = 50;

    // A wrapping label's height for `width` (the intro and the status texts are longer in pt-BR).
    static int textHeight (const juce::Label& label, int width, int minimum)
    {
        juce::AttributedString text;
        text.append (label.getText(), label.getFont());
        juce::TextLayout layout;
        layout.createLayout (text, (float) juce::jmax (1, width - label.getBorderSize().getLeftAndRight()));
        return juce::jmax (minimum, (int) std::ceil (layout.getHeight()) + label.getBorderSize().getTopAndBottom() + 2);
    }

    // Places the content for `width` and returns its height. The device selector is given the width first and then
    // keeps the height it chose for itself, so nothing below it can overlap it.
    int layoutBody (int width)
    {
        const juce::ScopedValueSetter<bool> busy (layingOut, true);
        auto r = juce::Rectangle<int> (0, 0, width, 100000).reduced (20, 0);
        r.removeFromTop (16);
        const auto w = r.getWidth();
        title.setBounds (r.removeFromTop (30));
        intro.setBounds (r.removeFromTop (textHeight (intro, w, 22)));
        r.removeFromTop (8);

        // round 190jp (design190ia SG-24): the Language row on the audio device selector's grid (JUCE's selector puts
        // its labels right-aligned in the left 35 % and its boxes from there, 60 % wide)
        auto row = r.removeFromTop (0);
        if (! cardAsked) // (round 190yv, ac1f8a: the welcome card asked for both)
        {
            row = r.removeFromTop (26);
            const auto gridX = juce::roundToInt ((float) w * 0.35f);
            languageLabel.setBounds (row.removeFromLeft (gridX).withTrimmedRight (5));
            languageBox.setBounds (row.removeFromLeft (juce::jmin (juce::roundToInt ((float) w * 0.6f), row.getWidth())));
            r.removeFromTop (20);

            workflowLabel.setBounds (r.removeFromTop (24));
            r.removeFromTop (8);
            workflowIntro.setBounds (r.removeFromTop (textHeight (workflowIntro, w, 18)));
            r.removeFromTop (4);
            for (int i = 0; i < layoutstyle::count; ++i)
            {
                styleChoices[(std::size_t) i].setBounds (r.removeFromTop (22));
                styleNotes[(std::size_t) i].setBounds (r.removeFromTop (textHeight (styleNotes[(std::size_t) i], w, 18)));
                r.removeFromTop (2);
            }
            r.removeFromTop (20);
        }
        else
            r.removeFromTop (6);

        audioLabel.setBounds (r.removeFromTop (24));
        devices.setBounds (r.getX(), r.getY(), w, 200); // its resized() sets its own height
        r.removeFromTop (juce::jmax (0, devices.getHeight() - 18)); // it ends with an empty row of its own
        r.removeFromTop (6);
        if (noDeviceNote.isVisible()) // round 190yv (ac1f8a): no device opened: what to do next
        {
            noDeviceNote.setBounds (r.removeFromTop (textHeight (noDeviceNote, w, 22)));
            auto buttons = r.removeFromTop (26);
            audioSettings.setBounds (buttons.removeFromLeft (theme::buttonWidth (audioSettings, 140, 260)));
            buttons.removeFromLeft (10);
            withoutAudio.setBounds (buttons.removeFromLeft (theme::buttonWidth (withoutAudio, 160, 300)));
            r.removeFromTop (10);
        }
        if (audioCheck != nullptr) // (round 190gh)
        {
            const auto h = audioCheckHeight (*audioCheck, w);
            audioCheck->setBounds (r.getX(), r.getY(), w, h);
            r.removeFromTop (h + 6);
        }

        r.removeFromTop (14);
        flLabel.setBounds (r.removeFromTop (24));
        r.removeFromTop (4);
        flStatus.setBounds (r.removeFromTop (textHeight (flStatus, w, 22)));
        r.removeFromTop (20);

        foldersLabel.setBounds (r.removeFromTop (24));
        r.removeFromTop (8);
        auto list = r.removeFromTop (118);
        auto buttons = list.removeFromRight (juce::jmin (150, w / 3));
        folders.setBounds (list.withTrimmedRight (8));
        addFolder.setBounds (buttons.removeFromTop (26));
        buttons.removeFromTop (6);
        removeFolder.setBounds (buttons.removeFromTop (26));
        buttons.removeFromTop (6);
        resetFolders.setBounds (buttons.removeFromTop (26));
        r.removeFromTop (10);

        row = r.removeFromTop (26);
        scanNow.setBounds (row.removeFromLeft (150));
        row.removeFromLeft (10);
        progressBar.setBounds (row);
        r.removeFromTop (4);
        scanStatus.setBounds (r.removeFromTop (textHeight (scanStatus, w, 22)));
        scanAtStart.setBounds (r.removeFromTop (24));
        if (menuEntry.isVisible())
            menuEntry.setBounds (r.removeFromTop (24));
        if (checkUpdates.isVisible()) // (round 190ns, issue #233)
        {
            r.removeFromTop (20);
            updatesLabel.setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
            checkUpdates.setBounds (r.removeFromTop (24));
            updatesNote.setBounds (r.removeFromTop (textHeight (updatesNote, w, 22)));
        }
        r.removeFromTop (12);
        return r.getY();
    }

    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override
    {
        if (wasResized && ! layingOut)
            triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override
    {
        if (onIdealHeightChanged)
            onIdealHeightChanged(); // the owner resizes this (which lays it out again)
        else
            resized();
    }

private:
    int getNumRows() override { return folderList.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (selected)
            g.fillAll (theme::colour::accentMuted);
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::body));
        g.drawText (folderList[row], 8, 0, width - 16, height, juce::Justification::centredLeft, true);
    }

    void chooseFolder()
    {
        chooser = lynx::ui::makeFileChooser (tr ("Plugin folder"), juce::File(), "");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& c) {
            if (const auto folder = c.getResult(); folder.isDirectory())
            {
                folderList.addIfNotAlreadyThere (folder.getFullPathName(), true);
                folders.updateContent();
                folders.repaint();
            }
        });
    }

    void saveFolders()
    {
        juce::FileSearchPath paths;
        for (const auto& f : folderList)
            paths.add (juce::File (f));
        engine.getPluginHost().setPluginFolders (paths);
        setBackgroundScanAtStart (scanAtStart.getToggleState());
    }

    // The style chosen in the Workflow list (0 Pattern, 1 Clip-launch, 2 Simple).
    int chosenStyle() const
    {
        for (int i = 0; i < layoutstyle::count; ++i)
            if (styleChoices[(std::size_t) i].getToggleState())
                return i;
        return initialStyle;
    }

    void finishSetup()
    {
        saveFolders();
        if (const auto style = chosenStyle(); style != initialStyle && onLayoutStyle) // (before close() deletes this)
            onLayoutStyle (style);
        markSetupWizardDone();
        if (updater::offered()) // (round 190ns, issue #233: the choice made here; ticked, the first check runs now)
        {
            updater::setAutomatic (checkUpdates.getToggleState());
            if (checkUpdates.getToggleState())
                updater::startAutomaticCheck();
        }
        if (runningAsAppImage())
            setAppImageMenuEntry (menuEntry.getToggleState());
        // (keeps going after the window closes) only when asked for: with "every start" unticked, nothing scans here
        // (round 190fp: a scan can bring up one licence box per expired plugin)
        if (autoscan::onWizardFinish (scanAtStart.getToggleState(), scanStarted))
            engine.getPluginHost().startBackgroundScan();
        const auto chosen = languageBox.getSelectedId() - 1;
        const auto& languages = i18n::languages();
        const auto language = chosen >= 0 && chosen < (int) languages.size() ? juce::String (languages[(std::size_t) chosen].id) : i18n::saved();
        auto languageCallback = onLanguage;
        auto close = onClose;
        if (close)
            close(); // deletes this
        if (! cardAsked && language != i18n::saved() && languageCallback) // (round 190yv: the card's own choice stands)
            languageCallback (language);
    }

    void updateScanStatus()
    {
        const auto s = shotScanState ? *shotScanState : engine.getPluginHost().backgroundScan();
        progress = s.running ? s.progress : 0.0;
        const auto count = engine.getPluginHost().getKnownPlugins().getNumTypes();
        if (s.running)
            scanStatus.setText (tr ("Scanning in the background: {0}", { s.file }), juce::dontSendNotification);
        else if (s.finished > 0)
            scanStatus.setText (tr ("Scan finished: {0} new, {1} plugins known.", { juce::String (s.found), juce::String (count) }), juce::dontSendNotification);
        else
            scanStatus.setText (tr ("{0} plugins known. Scanning runs in the background; you can close this window.", { juce::String (count) }),
                                juce::dontSendNotification);
        scanNow.setEnabled (! s.running);
        // issue #529: the bar shows only while a scan runs, and says what it is; a finished scan is the line below's (the
        // bar stayed full, a red pill with no text)
        if (s.running)
        {
            barText = s.progress >= 0.0f && s.progress <= 1.0f ? tr ("Scanning plugins… {0} %", { juce::String (juce::roundToInt (s.progress * 100.0f)) })
                                                               : tr ("Scanning plugins…");
            progressBar.setTextToDisplay (barText);
        }
        progressBar.setVisible (s.running);
    }

    void timerCallback() override
    {
        updateScanStatus();
        updateNoDevice (true);
    }

    // round 190yv (ac1f8a): the "no audio device" row while no output device is open (a device chosen above, or in
    // Settings › Audio, hides it again). Only in the live wizard: the --snapshot content has no `onClose` and no device.
    void updateNoDevice (bool relayout)
    {
        const auto none = onClose != nullptr && persistentDevices && engine.getDeviceManager().getCurrentAudioDevice() == nullptr;
        if (none == noDeviceNote.isVisible())
            return;
        noDeviceNote.setVisible (none);
        audioSettings.setVisible (none);
        withoutAudio.setVisible (none);
        if (relayout)
            triggerAsyncUpdate(); // (the owner gives the panel its new height)
    }

public:
    bool asksLanguage() const { return ! cardAsked; } // round 190yv (ac1f8a, tests)
    bool scanBar (juce::String& text) const
    {
        text = progressBar.isVisible() ? barText : juce::String();
        return progressBar.isVisible();
    }
    bool showsNoDevice() const { return noDeviceNote.isVisible(); }

private:

    AudioEngine& engine;
    std::function<void (const juce::String&)> onLanguage;
    std::function<void()> onClose;
    std::function<void (int)> onLayoutStyle;
    int initialStyle = 0;

    juce::Component body; // the scrolling content
    juce::Viewport viewport;
    bool layingOut = false;
    juce::Label title, intro, flStatus, scanStatus, workflowIntro;
    SectionLabel workflowLabel { tr ("Workflow") };
    std::array<RadioChoice, layoutstyle::count> styleChoices { RadioChoice (tr ("Pattern workflow (default)")), RadioChoice (tr ("Clip-launch workflow")),
                                                               RadioChoice (tr ("Simple workflow")) };
    std::array<juce::Label, layoutstyle::count> styleNotes {
        juce::Label ({}, tr ("Pattern workflow: works the way FL Studio does, with the Channel Rack, Piano Roll, Playlist and Mixer.")),
        juce::Label ({}, tr ("Clip-launch workflow: clips and scenes launched from a grid, in the style of Ableton Live, with a Session mixer and the clip and device views; patterns and the Channel Rack stay one click away.")),
        juce::Label ({}, tr ("Simple workflow: BandLab's approachable one-window style mixed with FL Studio Mobile's way of working, with tracks and a timeline, loops, pads and quick recording; FL Studio Mobile projects (.flm) open too."))
    };
    juce::Label languageLabel { {}, tr ("Language") };
    SectionLabel audioLabel { tr ("Audio output") }, flLabel { "FL Studio" },
        foldersLabel { tr ("Plugin folders ({0})", { platform::pluginFormatNames() }) };
    juce::ComboBox languageBox;
    juce::AudioDeviceSelectorComponent devices;
    std::unique_ptr<juce::Component> audioCheck; // (round 190gh, B23)
    bool persistentDevices = true;
    juce::StringArray folderList;
    juce::ListBox folders;
    juce::TextButton addFolder { tr ("Add folder...") }, removeFolder { tr ("Remove") }, resetFolders { tr ("Suggested folders") };
    juce::TextButton scanNow { tr ("Scan now") }, skip { tr ("Skip") }, finish { tr ("Finish") };
    double progress = 0.0;
    juce::ProgressBar progressBar { progress };
    juce::String barText; // (issue #529: what the bar says while a scan runs)
    juce::ToggleButton scanAtStart { tr ("Look for new plugins in the background at every start") };
    juce::ToggleButton menuEntry { tr ("Show LYNX SHARE in the applications menu and open .lynx files with it") };
    // round 190ns (issue #233): the automatic update check, the only connection LYNX SHARE makes by itself
    SectionLabel updatesLabel { tr ("Updates") };
    juce::ToggleButton checkUpdates { tr ("Check for updates automatically") };
    juce::Label updatesNote { {}, tr ("A few seconds after start-up LYNX SHARE asks GitHub for the newest version number; nothing about you is sent. "
                                      "It is the only connection LYNX SHARE makes by itself: plugin scans and everything else stay on this computer.") };
    std::unique_ptr<juce::FileChooser> chooser;
    bool scanStarted = false;
    // round 190yv (K-onboarding ac1f8a)
    bool cardAsked = false; // made from the welcome card's "More setup": no Language / Workflow rows
    juce::Label noDeviceNote { {}, tr ("No audio device could be opened. Choose one above, open the audio settings, or go on without sound for now.") };
    juce::TextButton audioSettings { tr ("Audio settings...") }, withoutAudio { tr ("Continue without audio") };
};

// The wizard on top of the main window (round 140; it was a separate window before, so the first start showed
// only the wizard and not the DAW): the DAW stays visible, dimmed, behind a centred panel. Escape = Skip.
class WizardOverlay final : public juce::Component
{
public:
    WizardOverlay (AudioEngine& engine, std::function<void (const juce::String&)> onLanguage, std::function<void()> close, int style,
                   std::function<void (int)> onStyle)
        : wizard (engine, std::move (onLanguage), std::move (close), style, std::move (onStyle))
    {
        setWantsKeyboardFocus (true);
        wizard.onIdealHeightChanged = [this] { resized(); };
        addAndMakeVisible (wizard);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.45f));
        const auto panel = wizard.getBounds().toFloat();
        for (int i = 1; i <= 6; ++i) // a soft shadow
        {
            g.setColour (juce::Colours::black.withAlpha (0.08f));
            g.drawRoundedRectangle (panel.expanded ((float) i), 4.0f + (float) i, 2.0f);
        }
        // round 190jp (design190ia SG-20): the one LYNX dialog frame (1 px frame, the 3 px accent strip on top) instead of
        // a red outline of its own; the wizard's big title stays in its body (SG-24)
        const auto frame = wizard.getBounds().expanded (1).withTop (wizard.getY() - 1 - ui::dialog::accentStrip);
        ui::dialog::paintFrame (g, frame.toFloat(), ui::dialog::Kind::window, false);
    }

    void resized() override
    {
        const auto area = getLocalBounds().reduced (16);
        const auto width = juce::jmin (680, area.getWidth());
        const auto height = juce::jmin (wizard.getIdealHeight (width), area.getHeight());
        wizard.setBounds (area.withSizeKeepingCentre (width, height));
        wizard.resized(); // getIdealHeight laid it out without a scroll bar
        repaint();
    }

    void visibilityChanged() override
    {
        if (isShowing())
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (this)] {
                if (safe != nullptr && safe->isShowing())
                    safe->grabKeyboardFocus();
            });
    }

    // modal for the window behind it: its keys (the typing piano, shortcuts) don't reach the DAW
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
            wizard.skipSetup();
        return true;
    }
    bool keyStateChanged (bool) override { return true; }

private:
    SetupWizard wizard;
};
} // namespace

std::unique_ptr<juce::Component> makeSetupWizardContent (AudioEngine& engine, std::function<void (const juce::String&)> onLanguage,
                                                         std::function<void()> onClose, int layoutStyle, std::function<void (int)> onLayoutStyle)
{
    return std::make_unique<SetupWizard> (engine, std::move (onLanguage), std::move (onClose), layoutStyle, std::move (onLayoutStyle));
}

std::unique_ptr<juce::Component> makeSetupWizardOverlay (AudioEngine& engine, std::function<void (const juce::String&)> onLanguage,
                                                         std::function<void()> onClose, int layoutStyle, std::function<void (int)> onLayoutStyle)
{
    return std::make_unique<WizardOverlay> (engine, std::move (onLanguage), std::move (onClose), layoutStyle, std::move (onLayoutStyle));
}

bool setupWizardDone()
{
    return safewrite::existsLatest (setupFile());
}

void markSetupWizardDone()
{
    if (! safewrite::existsLatest (setupFile()))
        safewrite::saveSetting (setupFile(), juce::Time::getCurrentTime().toISO8601 (true));
}

bool backgroundScanAtStart()
{
    return safewrite::loadTextLatest (scanAtStartFile()).trim() != "0";
}

void setBackgroundScanAtStart (bool on)
{
    safewrite::saveSetting (scanAtStartFile(), on ? "1" : "0");
}
// --- round 190yv (K-onboarding ac1f8a) ---------------------------------------------------------------------------------------
void setupWizardAfterWelcomeCard() { afterWelcomeCard = true; }

bool setupWizardAsksLanguageForTests (juce::Component& content)
{
    auto* w = dynamic_cast<SetupWizard*> (&content);
    return w != nullptr && w->asksLanguage();
}

void setupWizardScanStateForShots (std::optional<PluginHost::ScanState> state)
{
    shotScanState = std::move (state);
}

bool setupWizardScanBarForTests (juce::Component& content, juce::String& text)
{
    auto* w = dynamic_cast<SetupWizard*> (&content);
    return w != nullptr && w->scanBar (text);
}

bool setupWizardShowsNoDeviceForTests (juce::Component& content)
{
    auto* w = dynamic_cast<SetupWizard*> (&content);
    return w != nullptr && w->showsNoDevice();
}
} // namespace lynx
