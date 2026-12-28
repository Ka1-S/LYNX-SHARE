#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/Preferences.h"
#include "ui/Theme.h"

namespace lynx
{
class AudioEngine;

// The app-wide options of Settings › General. MainComponent owns most of them (they were Options menu items);
// the page reads them through SettingsHooks::getGeneral and hands every change back through setGeneral.
struct GeneralOptions
{
    juce::String language;      // i18n id ("en", "pt-BR")
    juce::String uiFont;        // family; empty: the platform's default (ui-font.txt, read at start-up)
    int boldText = 0;           // Bold text, textsize::Bold: off, labels, all (round 190jp; ui-bold-text.txt, read at start-up)
    int textSize = 100;         // Text size, percent of each text role (issue #189; ui-text-size.txt, read at start-up)
    bool condensedLabels = false; // "Condensed labels (FL style)" (round 190je; ui-condensed-labels.txt, read at start-up)
    int uiScale = 100;          // percent
    bool compactMenus = true;   // menu density: compact (native-like rows) or comfortable (round 163)
    bool waveSpectral = false, waveStereo = false;
    int noteNames = 0;          // notenames::Style: English, Germanic, Solfège (round 165f)
    bool noteFlats = false;     // black notes as flats
    bool noteNamesEveryKey = false; // the Piano roll names every key (LYNX, round 170a; off as notenames::everyKey, round 190qx; = Key labels › All notes since round 190vt)
    bool rackPlayheadColumn = true; // the Channel Rack's playhead column + bar marks (LYNX, round 170a)
    bool rackStepsChannelColour = true; // lit Channel Rack steps in their channel's colour (LYNX, round 170a2)
    bool splash = true, startupSound = true, scanAtStart = true;
    bool supportNote = true; // round 190fq: "Show the support note" (ui/SupportLynx.h; the note's own file)
    bool openInRunning = true; // round 190xd: a double-clicked project opens in the running window (ui/LynxWindows.h handOff)
    int startupProject = 1;       // issue #123: FL's "Startup project" (StartupProject: 0 empty, 1 default template, 2 last)
    int newTrackSlots = 10;       // FL 2026.2's "Number of effect slots on new mixer tracks" (round 190qf; 1 .. 25, 10 as FL)
    juce::String defaultTemplate; // issue #123: TemplateChoice::toText of FL's "Default template" ("" = LYNX's default)
    bool menuEntry = false;     // Linux AppImage: LYNX in the applications menu + the .lynx file type (round 161)
    bool typingPiano = true, keepEditorsOpen = false, rememberSeek = true;
    int layoutStyle = 0; // Settings › General › Workflow (rounds 181a, 184a): layoutstyle::Style, 0 = Pattern workflow, the default
    bool alsSessionOnPlaylist = false; // Settings › General › Workflow (round 181c): a Live set's Session clips → the clip grid (default) or the Playlist
    bool stretchedClipsLoop = true; // LYNX extra (issue #25): a stretched pattern clip loops its pattern; off = FL (once)
    bool disableTypingPriority = false; // FL's General › "Disable typing keyboard priority by default" (off, round 187a)
    bool autoClipsAtPlayback = true; // FL's General › "Create automation clips at the playback position" (on, round 177b)
    // FL's General › "Select first channel with notes when the pattern changes" (off by default; REA round 167j §5)
    bool selectFirstChannelWithNotes = false;
    bool monophonicPainting = false; // FL's "Monophonic painting in piano roll" (round 189o)
    bool alternateMeterScale = false; // FL's General › Miscellaneous "Alternate meter scale" (round 190lx, DF-61; off as in FL)
    // FL's General › "Detach all new plugins" (issue #116, off as in FL): new plugin windows open detached
    bool detachNewPlugins = false;
    bool autoSelectLinked = true; // FL's General › "Auto select linked modules" (on, round 187a)
    // round 177d (pain point 10, LYNX's own; off = FL, which shows the value in the hint bar only): the value of the
    // control under the mouse also shows next to the cursor (round 190qk: stays off by default — it cost idle CPU in --uiperf)
    bool hoverValues = false;
    int editPatternsIn = 0;     // 0 = Piano Roll when it has notes, 1 = Channel Rack, 2 = Piano Roll, 3 = ... or Event editor
    int knobWheel = 0;          // issue #302 (round 190sr): core/KnobWheel.h — 0 always (FL), 1 only with Ctrl, 2 never
    int macMenuBar = 0;         // issue #322 (round 190sw): core/MacMenuBar.h — 0 macOS's menu bar, 1 both (FL), 2 in the window
    int undoLevels = prefs::defaultUndoLevels;
    // FL's General › "Alternate undo mode" (round 167k; on: classic undo, Ctrl+Z steps back; off: Ctrl+Z undoes, then
    // redoes). On by default, as in FL 2026 (round 190mz, issue #214; core/UndoKeys.h)
    bool alternateUndo = true;
    int autosaveMinutes = prefs::defaultAutosaveMinutes; // 0 = never
    bool autosaveBeforeRisky = false; // round 190yw: FL's "& before risky operations" levels (prefs::editBackup)
    int autosaveKeep = prefs::defaultAutosaveKeep;
    bool askUnusedRecordings = true; // offer to delete takes a project no longer uses when it closes
    // FL's "Ask for data folder ... when saving unsaved projects" (round 190ue, PR #373): the first save of a new project
    // opens the Save as window (off: the file dialog; the window's "Don't show this in the future" turns it off)
    bool askSaveWindow = true;
    juce::File secondBackupFolder; // round 192b: "Also copy backups to" (none: off)
    bool keepOlderCopy = true; // round 192b: before the first save over a project of an older LYNX, a copy in the backup folder
    bool backupWaitsForQuiet = true; // round 177d: a backup waits while playing and right after MIDI input too
    int backupLongestWaitMinutes = prefs::defaultBackupLongestWaitMinutes; // ...and is written anyway after this long
    bool crossfadesInNewProjects = true; // FL's "Enable automatic crossfades in new projects" (Settings › Project; round 166e)
    bool linkTracksInNewProjects = false; // LYNX: "Link Playlist tracks to mixer tracks in new projects" (round 190gz, issue #170)
    int pluginSandbox = 0; // SandboxMode (engine/PluginSandbox.h): 0 in LYNX's process, 1 each instance, 2 per vendor, 3 all together, 4 per plugin
    bool pluginSubstitutes = true; // missing plugins play a LYNX equivalent (core/PluginSubstitutes.h)
    bool sampleAccurateAutomation = true; // round 190jg: automation at its own sample for CLAP / VST3 plugins (core/Instruments.h)
    bool limitEditors = true; // FL's "Limit the number of open plugin editors" (round 189o, core/EditorLimit.h; on as FL)
    int crashReports = 0;          // crashreport::Consent: 0 ask, 1 always send, 2 never (round 159)
    bool sessionCounter = false;   // round 190xv: the opt-in anonymous session counter (ui/SessionCounter.h), off by default
    bool checkUpdates = true;      // "Check for updates automatically" (ui/Updater.h, round 166b)
    int updateChannel = 1;         // round 190zb_b: update::Channel, 0 Stable, 1 Beta (the channel in force; saved only when changed)
    bool remoteControl = false;   // opt-in local control API
    bool reducedEffects = false;
    bool uiAnimations = true;      // round 179a: panel fades, hover fades, wheel glide (ui/Motion.h): the result in force
    int reduceMotion = 0;          // issue #520 (round 190zp): ui::motion::Reduce, 0 Follow system, 1 On, 2 Off
    bool artMotion = true;         // round 170j: the Themed plugins' art moves (falling petals, glows...)
    int animationRate = 0;         // round 174e2: playhead / meters / scopes at the display's refresh (0), or at most 60 / 30 Hz; -1 Balanced (190ip)
    // round 190jy (queue item 44; Windows): docked LYNX editors drawn by the main window (ui/WindowOwner.h), off by default
    bool editorsInMainWindow = false;
    bool backgroundAnimationCap = true; // round 190zh (M-idle 8f60a4): at most 30 Hz while another app has the focus (ui/FrameTicker.h)
    bool gpuRendering = true;      // Windows: Direct2D (JUCE 8's default) or GDI for every LYNX window (round 157a)
    int pluginStyle = -1;          // −1 automatic (each plugin its own style), else a skin::Style forced everywhere   // plugin editors without glows, blooms or the open animation (ui/PluginSkin.h)

    bool operator== (const GeneralOptions&) const = default;
};

// What the Settings window needs from the main window (all optional: the --snapshot mode passes none).
struct SettingsHooks
{
    std::function<void()> browserFoldersChanged;         // the Browser reloads its folder list
    std::function<GeneralOptions()> getGeneral;
    std::function<void (const GeneralOptions&)> setGeneral; // applies and saves
    std::function<void()> manageShortcuts, managePlugins;
    std::function<int()> shortcutSet;            // issue #412 (round 190vq): keys::ShortcutSet, 0 = FL Studio
    std::function<void (int)> setShortcutSet;    // saves it and reloads the key map
    std::function<void()> midiChanged;                   // the MIDI settings were changed (the engine already has them)
    // runs one of the main window's actions by id ("playlist.automationLanes"): the LYNX extras page switches a view
    // option exactly as its menu item does (round 190am)
    std::function<bool (const std::string&)> runAction;
    // Settings › Link's "Show Link Toggle" (round 190gl): the main toolbar's Link toggle shown, and showing / hiding it
    std::function<bool()> linkToggleShown;
    std::function<void (bool)> showLinkToggle;
    std::function<bool()> toolbarGrouped;            // the toolbar's Grouped look (round 190qg; the LYNX extras page)
    std::function<void (bool)> setToolbarGrouped;
    std::function<bool()> toolbarWorkTime;           // round 190ss (#306): the Working time panel shown
    std::function<void (bool)> setToolbarWorkTime;
    // round 190qx: Settings › General › Hints and warnings "Show tips" (the main window keeps it with its onboarding state)
    std::function<bool()> tipsShown;
    std::function<void (bool)> showTips;
    std::function<void()> offlineChanged; // round 190xr: Settings › General › Offline mode switched (the title says it)
    // round 190zc (C-settings fa0196): the page the window showed when it closed (Ctrl+, opens it again, kept across starts)
    std::function<void (int)> pageLeft;
};

// Settings pages (Settings window, ui/SettingsDialog.cpp)
std::unique_ptr<juce::Component> makeGeneralPage (AudioEngine& engine, const SettingsHooks& hooks, bool persistent);
std::unique_ptr<juce::Component> makeAudioPage (AudioEngine& engine, bool persistent);
std::unique_ptr<juce::Component> makeMidiPage (AudioEngine& engine, const SettingsHooks& hooks, bool persistent);
// Settings › LYNX extras (round 190am, decision D7): LYNX's own improvements that are off by default, each with its
// switch and one line of explanation (core/LynxExtras.h). The switches mirror the preferences the features already
// have: nothing is stored by the page itself.
std::unique_ptr<juce::Component> makeExtrasPage (AudioEngine& engine, const SettingsHooks& hooks, bool persistent);
// Settings › Ableton Link (round 190gl): Ableton Link Enabled / Disabled (Ableton's integration guidelines), then the
// reference DAW's Link page — "Show Link Toggle" (Show / Hide) and "Start Stop Sync" (On / Off). Its Link Audio section
// is left out: LYNX has no Link Audio.
std::unique_ptr<juce::Component> makeLinkPage (AudioEngine& engine, const SettingsHooks& hooks);
// Whether the extra `id` (core/LynxExtras.h) is on now, and switching it: the same variables and the same code paths
// as each feature's own menu item or check box.
bool lynxExtraOn (AudioEngine& engine, const SettingsHooks& hooks, std::string_view id);
void setLynxExtra (AudioEngine& engine, const SettingsHooks& hooks, std::string_view id, bool on, bool persistent);

// Issue #527 (round 190zy, pair shots only): true = Settings rows laid out as before (a long caption on its own line).
bool& rowsBefore527() noexcept;

// The autosave folder (%APPDATA%\LYNX\autosave).
juce::File autosaveFolder();

namespace settingsui
{
// a section title with a hairline under it
class SectionTitle final : public juce::Component
{
public:
    explicit SectionTitle (juce::String t = {}) : text (std::move (t)) {}
    void setText (const juce::String& t) { text = t; repaint(); }
    const juce::String& getText() const noexcept { return text; } // (issue #247: Settings' search reads it)

    void paint (juce::Graphics& g) override
    {
        g.setFont (theme::font (theme::type::small, true));
        g.setColour (theme::colour::textSecondary);
        g.drawText (text.toUpperCase(), 0, 0, getWidth(), getHeight() - 6, juce::Justification::bottomLeft);
        g.setColour (theme::colour::border);
        g.fillRect (0, getHeight() - 2, getWidth(), 1);
    }

private:
    juce::String text;
};

inline juce::Label& styleLabel (juce::Label& label, const juce::String& text, bool secondary = true)
{
    label.setText (text, juce::dontSendNotification);
    label.setFont (theme::font (theme::type::body));
    label.setColour (juce::Label::textColourId, secondary ? theme::colour::textSecondary : theme::colour::textPrimary);
    return label;
}

inline void styleNote (juce::Label& label, const juce::String& text)
{
    styleLabel (label, text);
    label.setFont (theme::font (theme::type::small));
    // (round 190oj WG-2: textDisabled read 3.97:1 on the pages; halfway to textSecondary is ~5.2:1 and keeps the notes a
    // step below the labels, in every theme)
    label.setColour (juce::Label::textColourId, theme::colour::textDisabled.interpolatedWith (theme::colour::textSecondary, 0.5f));
    label.setJustificationType (juce::Justification::topLeft);
}

inline void styleEditor (juce::TextEditor& editor)
{
    editor.setFont (theme::font (theme::type::body));
    editor.setIndents (8, 5);
}

// A vertical page that scrolls when the window is short: rows are laid out by `layout(width)`, which returns the
// content height.
class ScrollingPage : public juce::Component
{
public:
    ScrollingPage()
    {
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, true); // (sideways only below the page's minimumWidth, round 190bj)
        viewport.setScrollBarThickness (10);
        addAndMakeVisible (viewport);
    }

    void resized() override
    {
        viewport.setBounds (getLocalBounds().withTrimmedTop (fixedTop));
        // round 190bj (QA: Settings › MIDI at ~390 px lost each input row's switch and device name): below the page's
        // narrowest width its rows keep that width and the page scrolls sideways instead of squeezing them
        const auto narrow = getWidth() - viewport.getScrollBarThickness() < minimumWidth();
        const auto height = getHeight() - fixedTop - (narrow ? viewport.getScrollBarThickness() : 0);
        const auto width = juce::jmax (minimumWidth(), getWidth() - (needsScroll (height) ? viewport.getScrollBarThickness() : 0));
        content.setSize (width, juce::jmax (height, layout (width)));
    }

protected:
    virtual int layout (int width) = 0;
    // the narrowest width the page's rows are laid out at (a narrower window scrolls sideways)
    virtual int minimumWidth() const { return 560; }
    juce::Component& page() noexcept { return content; }

    void add (juce::Component& c) { content.addAndMakeVisible (c); }
    // round 190qx: a strip of this height along the page's top stays put while the rows scroll (the LYNX extras page's
    // intro and its FL-exact / Recommended buttons); the page places what it adds there with addFixed()
    void setFixedTop (int height) { fixedTop = juce::jmax (0, height); }
    int getFixedTop() const noexcept { return fixedTop; }
    void addFixed (juce::Component& c) { addAndMakeVisible (c); }
    juce::Viewport& pageViewport() noexcept { return viewport; }

private:
    int fixedTop = 0;
    bool needsScroll (int height) { return layout (juce::jmax (minimumWidth(), getWidth())) > height; }

    juce::Viewport viewport;
    juce::Component content;
};
} // namespace settingsui
} // namespace lynx
