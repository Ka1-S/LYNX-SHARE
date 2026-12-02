#include "ui/SaveProjectDialog.h"

#include "core/Templates.h"
#include "engine/ProjectFile.h"
#include "platform/Paths.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/SettingsPages.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

namespace lynx
{
namespace
{
using namespace settingsui;

class SaveProjectPanel final : public juce::Component
{
public:
    SaveProjectPanel (juce::File start, juce::String currentName, bool own, bool copy, SaveProjectCallback callback)
        : folder (std::move (start)), baseName (std::move (currentName)), onSave (std::move (callback))
    {
        if (folder == juce::File() || ! juce::File::isAbsolutePath (folder.getFullPathName()))
            folder = lynx::platform::documentsFolder().getChildFile ("LYNX/Projects");

        addAndMakeVisible (title);
        title.setText (tr ("Name and location"));

        styleLabel (nameLabel, tr ("Name"));
        addAndMakeVisible (nameLabel);
        styleEditor (name);
        name.setTextToShowWhenEmpty (tr ("Project"), theme::colour::textDisabled);
        name.onTextChange = [this] { updatePath(); };
        addAndMakeVisible (name);

        styleLabel (folderLabel, tr ("Location"));
        addAndMakeVisible (folderLabel);
        folderValue.setFont (theme::font (theme::type::body));
        folderValue.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        folderValue.setColour (juce::Label::backgroundColourId, theme::colour::bg0);
        folderValue.setMinimumHorizontalScale (0.55f);
        addAndMakeVisible (folderValue);
        choose.setButtonText (tr ("Choose..."));
        choose.onClick = [this] { pickFolder(); };
        addAndMakeVisible (choose);

        pathNote.setFont (theme::font (theme::type::small));
        pathNote.setColour (juce::Label::textColourId, theme::colour::textDisabled);
        pathNote.setMinimumHorizontalScale (0.5f);
        addAndMakeVisible (pathNote);

        ownFolder.setButtonText (tr ("Create a folder for the project"));
        ownFolder.setToggleState (own, juce::dontSendNotification);
        ownFolder.onClick = [this] { updatePath(); };
        addAndMakeVisible (ownFolder);

        copySamples.setButtonText (tr ("Copy used samples to the project folder"));
        copySamples.setTooltip (tr ("Samples from outside the project's folder are copied into Samples/Imported and the project uses the copies"));
        copySamples.setToggleState (copy, juce::dontSendNotification);
        addAndMakeVisible (copySamples);

        save.setButtonText (tr ("Save"));
        save.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        save.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        save.onClick = [this] { commit(); };
        addAndMakeVisible (save);
        cancel.setButtonText (tr ("Cancel"));
        cancel.onClick = [this] { closeToolWindowOf (*this); };
        addAndMakeVisible (cancel);

        refreshAutoName();
        updatePath();
        setSize (620, 232);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16, 14);
        auto bottom = area.removeFromBottom (30);
        cancel.setBounds (bottom.removeFromRight (90));
        bottom.removeFromRight (8);
        save.setBounds (bottom.removeFromRight (120));

        title.setBounds (area.removeFromTop (22));
        area.removeFromTop (8);

        constexpr int labelWidth = 84, rowHeight = 26, gap = 6;
        auto row = [&] (juce::Label& label, juce::Component& component) {
            auto r = area.removeFromTop (rowHeight);
            label.setBounds (r.removeFromLeft (labelWidth));
            component.setBounds (r);
            area.removeFromTop (gap);
        };

        row (nameLabel, name);
        {
            auto r = area.removeFromTop (rowHeight);
            folderLabel.setBounds (r.removeFromLeft (labelWidth));
            choose.setBounds (r.removeFromRight (90));
            r.removeFromRight (6);
            folderValue.setBounds (r);
            area.removeFromTop (gap);
        }
        pathNote.setBounds (area.removeFromTop (18).withTrimmedLeft (labelWidth));
        area.removeFromTop (10);
        ownFolder.setBounds (area.removeFromTop (22).withTrimmedLeft (labelWidth));
        area.removeFromTop (8);
        copySamples.setBounds (area.removeFromTop (22).withTrimmedLeft (labelWidth));
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::returnKey)
        {
            commit();
            return true;
        }
        return false;
    }

private:
    NewProjectSetup setup() const
    {
        NewProjectSetup s;
        s.name = name.getText().trim().toStdString();
        s.folder = folder.getFullPathName().toStdString();
        s.ownFolder = ownFolder.getToggleState();
        return s;
    }

    // the name follows the location (and the folder switch) until the user types one of their own
    void refreshAutoName()
    {
        const auto typed = name.getText().trim();
        if (typed.isNotEmpty() && typed != autoName)
            return;
        autoName = juce::String::fromUTF8 (freeProjectName (folder.getFullPathName().toStdString(), baseName.toStdString(),
                                                            ownFolder.getToggleState(), ProjectFile::extension).c_str());
        name.setText (autoName, juce::dontSendNotification);
    }

    void updatePath()
    {
        refreshAutoName();
        folderValue.setText ("  " + folder.getFullPathName(), juce::dontSendNotification);
        auto shown = setup();
        shown.name = freeProjectName (shown.folder, shown.name, shown.ownFolder, ProjectFile::extension);
        const auto path = newProjectPath (shown, ProjectFile::extension);
        pathNote.setText (path.empty() ? juce::String() : juce::String::fromUTF8 (path.c_str()).replaceCharacter ('/', juce::File::getSeparatorChar()),
                          juce::dontSendNotification);
        save.setEnabled (! path.empty());
    }

    void pickFolder()
    {
        chooser = lynx::ui::makeFileChooser (tr ("Folder for the project"), folder);
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                 [this] (const juce::FileChooser& fc) {
                                     if (fc.getResult() == juce::File())
                                         return;
                                     folder = fc.getResult();
                                     refreshAutoName();
                                     updatePath();
                                 });
    }

    void commit()
    {
        auto s = setup();
        s.name = freeProjectName (s.folder, s.name, s.ownFolder, ProjectFile::extension);
        if (s.folder.empty())
            return;
        const auto path = newProjectPath (s, ProjectFile::extension);
        if (path.empty())
            return;
        const auto file = juce::File (juce::String::fromUTF8 (path.c_str()).replaceCharacter ('/', juce::File::getSeparatorChar()));
        if (! file.getParentDirectory().createDirectory())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save"),
                                                    tr ("Could not create the folder {0}", { file.getParentDirectory().getFullPathName() }));
            return;
        }
        if (file.existsAsFile())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save"),
                                                    tr ("{0} already exists. Choose another name or folder.", { file.getFullPathName() }));
            return;
        }

        auto callback = onSave;
        const SaveProjectRequest request { file, s.ownFolder, copySamples.getToggleState() };
        closeToolWindowOf (*this);
        if (callback)
            callback (request);
    }

    juce::File folder;
    const juce::String baseName; // the name to try first (the current project's on Save as); empty: Project_N
    SaveProjectCallback onSave;
    juce::String autoName;
    SectionTitle title;
    juce::Label nameLabel, folderLabel, folderValue, pathNote;
    juce::TextEditor name;
    juce::TextButton choose { tr ("Choose...") };
    juce::ToggleButton ownFolder, copySamples;
    juce::TextButton save { tr ("Save") }, cancel { tr ("Cancel") };
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace

void showSaveProjectDialog (juce::File startFolder, juce::String currentName, bool ownFolder, bool copySamples,
                            SaveProjectCallback onSave)
{
    openToolWindow (std::make_unique<SaveProjectPanel> (std::move (startFolder), std::move (currentName), ownFolder, copySamples,
                                                        std::move (onSave)),
                    tr ("Save project"), "save-project");
}

std::unique_ptr<juce::Component> makeSaveProjectPanel (juce::File startFolder, juce::String currentName, bool ownFolder,
                                                       bool copySamples, SaveProjectCallback onSave)
{
    return std::make_unique<SaveProjectPanel> (std::move (startFolder), std::move (currentName), ownFolder, copySamples,
                                               std::move (onSave));
}
} // namespace lynx
