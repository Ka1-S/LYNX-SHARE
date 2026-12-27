#include "ui/ProjectFilesWindow.h"
#include "platform/FileTypes.h" // (round 191t: openWithSystem)

#include "engine/SafeText.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/MissingFilesDialog.h"
#include "ui/Theme.h"
#include "ui/WindowClosers.h"
#include "ui/WindowOwner.h"

namespace lynx
{
namespace
{
juce::String u8 (const std::string& s) { return lynx::utf8text::toJuce (s); }

juce::String userName (const std::string& user) { return missingFilesUserName (user); }

class ProjectFilesPanel final : public juce::Component, private juce::ListBoxModel
{
public:
    ProjectFilesPanel (ProjectFilesInfo i, ProjectFilesActions a) : info (std::move (i)), actions (std::move (a))
    {
        title.setText (tr ("Project files"), juce::dontSendNotification);
        ui::dialog::styleTitle (title);
        addAndMakeVisible (title);
        summary.setFont (theme::font (theme::type::body));
        summary.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        summary.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (summary);

        list.setModel (this);
        list.setRowHeight (46);
        list.setColour (juce::ListBox::backgroundColourId, theme::colour::bg0);
        list.setColour (juce::ListBox::outlineColourId, theme::colour::border);
        list.setOutlineThickness (1);
        addAndMakeVisible (list);

        // FL's actions, in FL's order of the clean-up: find what is missing, drop what the Playlist no longer uses, delete
        // what nothing uses and save, keep everything together
        missingButton.onClick = [this] { run (actions.missingFiles); };
        purgeButton.onClick = [this] { run (actions.purgeUnusedClips); };
        deleteButton.onClick = [this] { run (actions.deleteUnusedAndSave); };
        collectButton.onClick = [this] { run (actions.collectAndSave); };
        folderButton.onClick = [this] { run (actions.openProjectFolder); };
        closeButton.onClick = [this] {
            if (onCloseRequest)
                onCloseRequest();
        };
        for (auto* b : { &missingButton, &purgeButton, &deleteButton, &collectButton, &folderButton, &closeButton })
            addAndMakeVisible (b);
        ui::dialog::styleButton (closeButton, true);
        refresh();
        setSize (760, 560);
    }

    std::function<void()> onCloseRequest; // the window's; none in snapshots

    void setInfo (ProjectFilesInfo i)
    {
        info = std::move (i);
        list.deselectAllRows();
        list.updateContent();
        refresh();
    }

    void reload()
    {
        if (actions.reload)
            setInfo (actions.reload());
    }

    void selectForSnapshot (int row)
    {
        if (row >= 0)
            list.selectRow (row);
    }

    // (self-test) row `row` painted as the ListBox paints it; the number of rows
    int paintRowForTest (int row, juce::Graphics& g, int width)
    {
        paintListBoxItem (row, g, width, list.getRowHeight(), false);
        return getNumRows();
    }
    bool buttonEnabledForTest (int which) const
    {
        const juce::Button* buttons[] = { &missingButton, &purgeButton, &deleteButton, &collectButton, &folderButton };
        return which >= 0 && which < 5 && buttons[which]->isEnabled();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        g.setColour (theme::colour::border);
        g.drawHorizontalLine (ui::dialog::titleRowHeight, 0.0f, (float) getWidth());
    }

    void resized() override
    {
        auto area = getLocalBounds();
        title.setBounds (ui::dialog::titleRow (area));
        area.removeFromTop (ui::dialog::titleRowHeight + 1);
        summary.setBounds (area.removeFromTop (64).reduced (20, 12));
        auto footer = area.removeFromBottom (54).reduced (16, 12);
        closeButton.setBounds (footer.removeFromRight (150));
        footer.removeFromRight (8);
        folderButton.setBounds (footer.removeFromLeft (juce::jmin (footer.getWidth(), widthOf (folderButton))));
        area.reduce (16, 0);
        // FL's actions two by two (the long names of the 14 translations fit a half row each)
        auto actionRows = area.removeFromBottom (2 * 28 + 8);
        area.removeFromBottom (10);
        list.setBounds (area);
        const auto half = (actionRows.getWidth() - 8) / 2;
        auto top = actionRows.removeFromTop (28), bottom = actionRows.removeFromBottom (28);
        missingButton.setBounds (top.removeFromLeft (half));
        purgeButton.setBounds (top.removeFromRight (half));
        deleteButton.setBounds (bottom.removeFromLeft (half));
        collectButton.setBounds (bottom.removeFromRight (half));
    }

private:
    static int widthOf (const juce::Button& b)
    {
        return juce::jmax (110, juce::GlyphArrangement::getStringWidthInt (juce::Font (theme::font (theme::type::body)), b.getButtonText()) + 28);
    }

    void run (const std::function<void()>& action)
    {
        if (! action)
            return;
        action();
        // (the action may open its own window or ask first: the list follows a moment later, and again when this window
        // comes back to the front)
        juce::Timer::callAfterDelay (600, [safe = juce::Component::SafePointer<ProjectFilesPanel> (this)] {
            if (safe != nullptr)
                safe->reload();
        });
    }

    void refresh()
    {
        const auto c = projectfiles::count (info.entries);
        auto text = tr ("{0} samples used in project, {1} missing, {2} unused recordings", { juce::String (c.used), juce::String (c.missing), juce::String (c.unusedRecordings) });
        text << "\n" << (info.projectFile != juce::File() ? info.projectFile.getFullPathName() : tr ("Not saved yet"));
        summary.setText (text, juce::dontSendNotification);
        missingButton.setEnabled ((bool) actions.missingFiles && c.missing > 0);
        purgeButton.setEnabled ((bool) actions.purgeUnusedClips);
        deleteButton.setEnabled ((bool) actions.deleteUnusedAndSave);
        collectButton.setEnabled ((bool) actions.collectAndSave);
        folderButton.setEnabled ((bool) actions.openProjectFolder && info.projectFile.existsAsFile());
        list.updateContent();
        repaint();
    }

    int getNumRows() override { return (int) info.entries.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        const auto* e = listRowEntry (info.entries, row); // (rows past the end are asked for too, issue #165)
        if (e == nullptr)
            return;
        if (selected)
        {
            g.setColour (theme::colour::accentMuted);
            g.fillRect (0, 0, width, height);
            g.setColour (theme::colour::accent);
            g.fillRect (0, 3, 3, height - 6);
        }
        else if (row % 2 == 1)
        {
            g.setColour (theme::colour::bg1);
            g.fillRect (0, 0, width, height);
        }
        juce::StringArray users;
        for (const auto& u : e->usedBy)
            users.add (userName (u));
        const auto right = e->unusedRecording ? tr ("unused") : users.joinIntoString (", ");
        const auto dot = e->missing ? theme::colour::warning : e->unusedRecording ? theme::colour::textDisabled : theme::colour::ledOn;
        auto detail = u8 (e->path);
        auto detailColour = theme::colour::textDisabled;
        if (e->missing)
        {
            detail = tr ("missing") + "   " + detail;
            detailColour = theme::colour::warning.withAlpha (0.85f);
        }

        g.setColour (dot);
        g.fillEllipse (14.0f, 12.0f, 8.0f, 8.0f);
        const auto rightWidth = juce::jmin (width / 3, juce::GlyphArrangement::getStringWidthInt (juce::Font (theme::font (theme::type::small)), right) + 8);
        g.setFont (theme::font (theme::type::body, true));
        g.setColour (e->unusedRecording ? theme::colour::textSecondary : theme::colour::textPrimary);
        g.drawText (u8 (pathFileName (e->path)), 32, 5, width - 44 - rightWidth, 18, juce::Justification::centredLeft, true);
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textSecondary);
        g.drawText (right, width - 12 - rightWidth, 5, rightWidth, 18, juce::Justification::centredRight, true);
        g.setColour (selected && detailColour == theme::colour::textDisabled ? theme::colour::textSecondary : detailColour);
        g.drawText (detail, 32, 24, width - 44, 16, juce::Justification::centredLeft, true);
    }

    juce::String getTooltipForRow (int row) override
    {
        const auto* e = listRowEntry (info.entries, row);
        return e != nullptr ? u8 (e->path) : juce::String();
    }

    // FL's Browser entry menu: System › Open parent folder / Locate file (double-click: Locate file)
    void listBoxItemClicked (int row, const juce::MouseEvent& m) override
    {
        const auto* e = listRowEntry (info.entries, row);
        if (e == nullptr || ! m.mods.isPopupMenu())
            return;
        const juce::File file (u8 (e->path));
        juce::PopupMenu menu;
        menu.addSectionHeader (file.getFileName());
        menu.addItem (tr ("Locate file"), file.existsAsFile(), false, [file] { file.revealToUser(); });
        menu.addItem (tr ("Open parent folder"), file.getParentDirectory().isDirectory(), false, [file] { lynx::openWithSystem (file.getParentDirectory()); });
        if (e->missing)
            menu.addItem (tr ("Missing files..."), (bool) actions.missingFiles, false, [this] { run (actions.missingFiles); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&list).withMousePosition());
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        if (const auto* e = listRowEntry (info.entries, row))
        {
            if (e->missing)
                run (actions.missingFiles);
            else if (const juce::File file (u8 (e->path)); file.existsAsFile())
                file.revealToUser();
        }
    }

    ProjectFilesInfo info;
    ProjectFilesActions actions;
    juce::Label title, summary;
    juce::ListBox list;
    juce::TextButton missingButton { tr ("Missing files...") }, purgeButton { tr ("Purge unused audio clips") },
        deleteButton { tr ("Delete unused recordings and save...") }, collectButton { tr ("Collect all and save") },
        folderButton { tr ("Open the project's folder") }, closeButton { tr ("Close") };
};

class ProjectFilesWindow final : public juce::DocumentWindow
{
public:
    explicit ProjectFilesWindow (std::unique_ptr<ProjectFilesPanel> p)
        : juce::DocumentWindow (tr ("Project files"), theme::colour::bg2, juce::DocumentWindow::closeButton, true), panel (p.get())
    {
        p->onCloseRequest = [this] { closeWindow(); };
        setUsingNativeTitleBar (true);
        setContentOwned (p.release(), true);
        setResizable (true, false);
        setResizeLimits (620, 420, 1600, 1200);
        centreWithSize (getWidth(), getHeight());
    }
    ~ProjectFilesWindow() override
    {
        if (current() == this)
            current() = nullptr;
    }

    static ProjectFilesWindow*& current()
    {
        static ProjectFilesWindow* open = nullptr;
        return open;
    }

    void closeButtonPressed() override { closeWindow(); }
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            closeWindow();
            return true;
        }
        return juce::DocumentWindow::keyPressed (key);
    }
    void activeWindowStatusChanged() override
    {
        if (isActiveWindow() && panel != nullptr)
            panel->reload(); // (an action's own window was answered, a file moved: the list as it is now)
    }
    void setInfo (ProjectFilesInfo info)
    {
        if (panel != nullptr)
            panel->setInfo (std::move (info));
    }
    void closeWindow()
    {
        if (! isVisible())
            return;
        setVisible (false);
        if (current() == this)
            current() = nullptr;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (this)] { delete safe.getComponent(); });
    }

    static inline const bool closesWithLynx = ui::registerWindowCloser ([] { ui::deleteOpenWindows<ProjectFilesWindow>(); });

private:
    ProjectFilesPanel* panel = nullptr;
};
} // namespace

void showProjectFilesWindow (ProjectFilesInfo info, ProjectFilesActions actions)
{
    if (auto* open = ProjectFilesWindow::current())
    {
        open->setInfo (std::move (info));
        open->toFront (true);
        return;
    }
    auto* window = new ProjectFilesWindow (std::make_unique<ProjectFilesPanel> (std::move (info), std::move (actions)));
    ProjectFilesWindow::current() = window;
    window->setVisible (true);
    keepAboveMainWindow (*window);
}

std::unique_ptr<juce::Component> makeProjectFilesPanel (ProjectFilesInfo info, ProjectFilesActions actions, int selectedRow)
{
    auto panel = std::make_unique<ProjectFilesPanel> (std::move (info), std::move (actions));
    panel->selectForSnapshot (selectedRow);
    return panel;
}

ProjectFilesInfo projectFilesSnapshotInfo()
{
    ProjectFilesInfo info;
    info.projectName = "My song";
    // (a made-up place, the same in every shot: not this computer's own folders)
   #if JUCE_WINDOWS
    const juce::String root ("C:\\Users\\Producer\\Documents\\LYNX\\Projects");
   #else
    const juce::String root ("/Users/producer/Documents/LYNX/Projects");
   #endif
    info.projectFile = juce::File (root).getChildFile ("My song.lynx");
    const auto folder = info.projectFile.getParentDirectory();
    auto at = [&folder] (const char* rel) { return folder.getChildFile (rel).getFullPathName().toStdString(); };
    info.entries = {
        { at ("Samples/Kick 01.wav"), { "Kick" }, false, false },
        { at ("Samples/Snare tight.wav"), { "Snare", "Audio clip: Fill" }, false, false },
        { at ("Loops/Pad texture 120bpm.wav"), { "Audio clip: Pad", "Insert 3: effect" }, false, false },
        { "D:/Old drive/Vocals/Lead take 3.wav", { "Audio clip: Lead vocal" }, true, false },
        { at ("Audio/Recorded/My song_Insert 2_1.wav"), {}, false, true },
        { at ("Audio/Recorded/My song_Insert 2_2.wav"), {}, false, true },
    };
    return info;
}

juce::String projectFilesSelfTest()
{
    auto info = projectFilesSnapshotInfo();
    int ran = 0;
    ProjectFilesActions actions;
    actions.missingFiles = [&ran] { ++ran; };
    actions.purgeUnusedClips = [&ran] { ++ran; };
    actions.deleteUnusedAndSave = [&ran] { ++ran; };
    actions.collectAndSave = [&ran] { ++ran; };
    ProjectFilesPanel panel (info, actions);
    // (software images: a native one on Windows (Direct2D) is drawn only when its Graphics ends, and the pixels are read here)
    for (const auto scale : { 1.0f, 1.5f })
    {
        juce::Image image (juce::Image::ARGB, juce::roundToInt (760 * scale), juce::roundToInt (560 * scale), true, juce::SoftwareImageType());
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (scale));
        panel.setBounds (0, 0, 760, 560);
        panel.paintEntireComponent (g, false);
    }
    // every kind of row paints something; a row past the end paints nothing
    for (int row = 0; row <= (int) info.entries.size(); ++row)
    {
        juce::Image image (juce::Image::ARGB, 700, 46, true, juce::SoftwareImageType());
        int rows = 0;
        {
            juce::Graphics g (image);
            rows = panel.paintRowForTest (row, g, 700);
        }
        bool any = false;
        for (int y = 0; y < 46 && ! any; ++y)
            for (int x = 0; x < 700 && ! any; ++x)
                any = image.getPixelAt (x, y).getAlpha() > 0;
        if (rows != (int) info.entries.size())
            return "ERROR " + juce::String (rows) + " rows for " + juce::String ((int) info.entries.size()) + " entries";
        if (row < rows && ! any)
            return "ERROR row " + juce::String (row) + " painted nothing";
        if (row >= rows && any)
            return "ERROR row " + juce::String (row) + " past the end painted";
    }
    // Missing files... is there while something is missing; the folder button needs a saved project on disk
    if (! panel.buttonEnabledForTest (0) || ! panel.buttonEnabledForTest (1) || ! panel.buttonEnabledForTest (2) || ! panel.buttonEnabledForTest (3))
        return "ERROR an action button is disabled with its action given";
    info.entries.erase (info.entries.begin() + 3); // (the missing one)
    panel.setInfo (info);
    if (panel.buttonEnabledForTest (0))
        return "ERROR Missing files... enabled with nothing missing";
    if (panel.buttonEnabledForTest (4))
        return "ERROR Open the project's folder enabled for a project not on disk";
    return "OK " + juce::String ((int) info.entries.size()) + " rows, painted at 100 % and 150 %";
}
} // namespace lynx
