#include "ui/SaveProjectDialog.h"
#include "engine/SafeText.h"

#include "core/Templates.h"
#include "engine/ProjectFile.h"
#include "platform/Paths.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/Icons.h"
#include "ui/SettingsPages.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

namespace lynx
{
juce::File defaultProjectsFolder()
{
    return lynx::platform::documentsFolder().getChildFile ("LYNX").getChildFile ("Projects");
}

namespace
{
using namespace settingsui;

juce::String fromStd (const std::string& s) { return lynx::utf8text::toJuce (s); }

// FL's folded panel header ("Information..." / "Information"): a section title that opens and closes its panel
class FoldHeader final : public juce::Button
{
public:
    FoldHeader() : juce::Button ("information") {}
    void setOpen (bool shouldBeOpen)
    {
        open = shouldBeOpen;
        repaint();
    }

    void paintButton (juce::Graphics& g, bool hover, bool) override
    {
        g.setFont (theme::font (theme::type::small, true));
        g.setColour (hover ? theme::colour::textPrimary : theme::colour::textSecondary);
        auto r = getLocalBounds();
        const auto chevron = r.removeFromRight (16).toFloat().withSizeKeepingCentre (8.0f, 5.0f).translated (0.0f, -3.0f);
        g.drawText ((tr ("Information") + (open ? juce::String() : juce::String ("..."))).toUpperCase(), r.withTrimmedBottom (6),
                    juce::Justification::bottomLeft);
        juce::Path p; // a chevron: down when folded (it opens), up when open
        if (open)
            p.addTriangle (chevron.getX(), chevron.getBottom(), chevron.getRight(), chevron.getBottom(), chevron.getCentreX(), chevron.getY());
        else
            p.addTriangle (chevron.getX(), chevron.getY(), chevron.getRight(), chevron.getY(), chevron.getCentreX(), chevron.getBottom());
        g.fillPath (p);
        g.setColour (theme::colour::border);
        g.fillRect (0, getHeight() - 2, getWidth(), 1);
    }

private:
    bool open = false;
};

class SaveProjectPanel final : public juce::Component
{
public:
    SaveProjectPanel (SaveProjectSetup s, SaveProjectCallback callback, SaveProjectConfirm confirmQuestion)
        : setup (std::move (s)), onDone (std::move (callback)), confirm (std::move (confirmQuestion))
    {
        if (setup.defaultFolder == juce::File())
            setup.defaultFolder = defaultProjectsFolder();
        folder = setup.folder != juce::File() && juce::File::isAbsolutePath (setup.folder.getFullPathName()) ? setup.folder : setup.defaultFolder;
        if (! confirm)
            confirm = [] (const juce::String& title, const juce::String& text, std::function<void (bool)> answer) {
                auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::WarningIcon);
                w->getProperties().set ("question", text); // (the checks read which question is open)
                w->addButton (tr ("Yes"), 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton (tr ("No"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true, juce::ModalCallbackFunction::create ([answer] (int r) { answer (r == 1); }), true);
            };

        addAndMakeVisible (nameTitle);
        nameTitle.setText (tr ("Name and location"));

        styleLabel (nameLabel, tr ("Name"), false);
        addAndMakeVisible (nameLabel);
        styleEditor (name);
        name.setComponentID ("name");
        name.setSelectAllWhenFocused (true);
        name.onTextChange = [this] { updatePath(); };
        name.onReturnKey = [this] { commit(); };
        name.onEscapeKey = [this] { cancel(); };
        addAndMakeVisible (name);
        focusOnOpen (name); // (FL: the name is selected, so typing replaces it)

        styleLabel (locationLabel, tr ("Location"), false);
        addAndMakeVisible (locationLabel);
        location.setComponentID ("location");
        location.setFont (theme::font (theme::type::body)); // (FL: the same size as the labels)
        location.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        location.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (location);

        autoButton.setComponentID ("auto");
        autoButton.setTooltip (tr ("Set to default project root folder"));
        autoButton.onClick = [this] { setFolder (setup.defaultFolder); };
        addAndMakeVisible (autoButton);
        browse.setComponentID ("browse");
        browse.setTooltip (tr ("Select a project folder..."));
        browse.onClick = [this] { pickFolder(); };
        addAndMakeVisible (browse);

        ownFolder.setComponentID ("ownFolder");
        ownFolder.setButtonText (tr ("Create new project folder"));
        ownFolder.setTooltip (tr ("Select to create a new project folder"));
        ownFolder.setToggleState (setup.ownFolder, juce::dontSendNotification);
        ownFolder.onClick = [this] { updatePath(); };
        addAndMakeVisible (ownFolder);

        copySamples.setComponentID ("copySamples");
        copySamples.setButtonText (tr ("Copy used samples to the project folder"));
        copySamples.setTooltip (tr ("Samples from outside the project's folder are copied into Samples/Imported and the project uses the copies"));
        copySamples.setToggleState (setup.copySamples, juce::dontSendNotification);
        addAndMakeVisible (copySamples);

        createdFiles.setComponentID ("createdFiles");
        createdFiles.addItem (tr ("Move"), 1);
        createdFiles.addItem (tr ("Copy"), 2);
        createdFiles.addItem (tr ("Don't move or copy"), 3);
        createdFiles.setSelectedId (juce::jlimit (0, 2, setup.createdFiles) + 1, juce::dontSendNotification);
        createdFiles.setTooltip (tr ("Choose what to do with created project files"));
        addAndMakeVisible (createdFiles);
        createdLabel.setText (tr ("files created for this project to the folder"), juce::dontSendNotification);
        createdLabel.setFont (theme::font (theme::type::body));
        createdLabel.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        createdLabel.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (createdLabel);

        infoHeader.setComponentID ("info");
        infoHeader.onClick = [this] { showInfo (! infoShown); };
        addAndMakeVisible (infoHeader);
        auto infoField = [this] (juce::Label& label, const juce::String& text, juce::TextEditor& editor, const char* id, const std::string& value) {
            styleLabel (label, text, false);
            addChildComponent (label);
            styleEditor (editor);
            editor.setComponentID (id);
            editor.setText (fromStd (value), false);
            editor.onReturnKey = [this] { commit(); };
            editor.onEscapeKey = [this] { cancel(); };
            addChildComponent (editor);
        };
        infoField (titleLabel, tr ("Title"), title, "title", setup.info.title);
        infoField (authorLabel, tr ("Author"), author, "author", setup.info.author);
        infoField (urlLabel, tr ("Web link"), url, "url", setup.info.url);
        infoField (genreLabel, tr ("Genre"), genre, "genre", setup.info.genre);

        dontShow.setComponentID ("dontShow");
        dontShow.setButtonText (tr ("Don't show this in the future"));
        addAndMakeVisible (dontShow);

        skip.setComponentID ("skip");
        skip.setButtonText (tr ("Skip"));
        skip.setTooltip (tr ("Skip to regular file browser"));
        skip.onClick = [this] { finish (SaveProjectRequest::Kind::skip, {}); };
        addAndMakeVisible (skip);
        save.setComponentID ("save");
        save.setButtonText (tr ("Save"));
        save.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        save.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        save.onClick = [this] { commit(); };
        addAndMakeVisible (save);
        cancelButton.setComponentID ("cancel");
        cancelButton.setButtonText (tr ("Cancel"));
        cancelButton.onClick = [this] { cancel(); };
        addAndMakeVisible (cancelButton);

        setName (tr ("Save as"));
        updatePath();
        setSize (width, foldedHeight);
    }

    void resized() override
    {
        // FL's arrangement (TNewProjForm at 100 %: 485 x 404, labels above their fields), in LYNX's look
        auto area = getLocalBounds().reduced (18, 8);
        auto bottom = area.removeFromBottom (32);
        cancelButton.setBounds (bottom.removeFromRight (80));
        bottom.removeFromRight (8);
        save.setBounds (bottom.removeFromRight (80));
        bottom.removeFromRight (8);
        skip.setBounds (bottom.removeFromRight (80));
        dontShow.setBounds (bottom.withTrimmedRight (8).withSizeKeepingCentre (bottom.getWidth() - 8, 22));
        area.removeFromBottom (12);

        nameTitle.setBounds (area.removeFromTop (26));
        area.removeFromTop (8);
        auto inset = [] (juce::Rectangle<int> r) { return r.withTrimmedLeft (14).withTrimmedRight (14); };
        nameLabel.setBounds (inset (area.removeFromTop (20)));
        name.setBounds (inset (area.removeFromTop (26)));
        area.removeFromTop (10);
        locationLabel.setBounds (inset (area.removeFromTop (20)));
        location.setBounds (inset (area.removeFromTop (18)));
        area.removeFromTop (4);
        {
            auto r = inset (area.removeFromTop (24));
            autoButton.setBounds (r.removeFromLeft (44));
            r.removeFromLeft (2);
            browse.setBounds (r.removeFromLeft (34));
        }
        area.removeFromTop (12);
        ownFolder.setBounds (inset (area.removeFromTop (22)));
        copySamples.setBounds (inset (area.removeFromTop (22)));
        area.removeFromTop (8);
        {
            auto r = inset (area.removeFromTop (24));
            createdFiles.setBounds (r.removeFromLeft (128));
            r.removeFromLeft (8);
            createdLabel.setBounds (r);
        }
        area.removeFromTop (14);
        infoHeader.setBounds (area.removeFromTop (24));
        area.removeFromTop (6);
        for (auto [label, editor] : { std::pair<juce::Label*, juce::TextEditor*> { &titleLabel, &title }, { &authorLabel, &author },
                                      { &urlLabel, &url }, { &genreLabel, &genre } })
        {
            label->setBounds (inset (area.removeFromTop (20)));
            editor->setBounds (inset (area.removeFromTop (26)));
            area.removeFromTop (6);
        }
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::returnKey)
        {
            commit();
            return true;
        }
        if (key == juce::KeyPress::escapeKey)
        {
            cancel();
            return true;
        }
        return false;
    }

private:
    static constexpr int width = 485, foldedHeight = 380, openHeight = 590;

    juce::String typedName() const { return name.getText().trim(); }
    // Round 192b: a whole path typed as the name ("/home/me/Songs/Track", "C:/Songs/Track.lynx", "~/Songs/") says the place and the
    // name; it became a folder called "_home_me_Songs_Track" in the projects folder. A folder that is there, or one written with a
    // separator at its end, is the place alone. A name with a slash in it ("AC/DC") stays a name. Nothing else: no file
    static juce::File typedPath (const juce::String& typed)
    {
       #if JUCE_WINDOWS
        const auto whole = typed.startsWith ("\\\\") || (typed.length() > 2 && typed[1] == ':' && (typed[2] == '\\' || typed[2] == '/'));
       #else
        const auto whole = typed.startsWithChar ('/') || typed.startsWith ("~/");
       #endif
        return whole ? juce::File (typed.replaceCharacter ('/', juce::File::getSeparatorChar())) : juce::File();
    }
    static bool endsAsFolder (const juce::String& typed) { return typed.endsWithChar ('/') || typed.endsWithChar (juce::File::getSeparatorChar()); }
    // What the disk says about a typed path: whether it is a folder, and the first free name in it. Asked on another thread while
    // it is typed and before it is written to: a server or a drive that is gone answers after seconds, or never
    struct Looked
    {
        juce::String typed;
        bool ownFolder = false, folder = false;
        juce::String freeName;
    };
    static Looked lookAt (const juce::String& typed, const juce::String& base, bool own)
    {
        Looked l { typed, own, false, {} };
        const auto path = typedPath (typed);
        l.folder = path != juce::File() && (endsAsFolder (typed) || path.isDirectory());
        if (l.folder)
            l.freeName = fromStd (freeProjectName (path.getFullPathName().toStdString(), base.toStdString(), own, ProjectFile::extension));
        return l;
    }
    bool lookedAtThis() const { return looked.typed == typedName() && looked.ownFolder == ownFolder.getToggleState(); }
    // `then` on the message thread; false: no thread
    bool lookLater (std::function<void (SaveProjectPanel&, const Looked&)> then)
    {
        return juce::Thread::launch ([safe = juce::Component::SafePointer<SaveProjectPanel> (this), typed = typedName(), base = setup.name, own = ownFolder.getToggleState(),
                                      then = std::move (then)]() mutable {
            auto answer = lookAt (typed, base, own);
            juce::MessageManager::callAsync ([safe, answer = std::move (answer), then = std::move (then)] {
                if (safe != nullptr)
                    then (*safe, answer);
            });
        });
    }
    // for the Location line: once the typing pauses; at most four questions wait for a disk that does not answer
    void askTheDisk()
    {
        if (lookedAtThis() || typedPath (typedName()) == juce::File())
            return;
        juce::Timer::callAfterDelay (200, [safe = juce::Component::SafePointer<SaveProjectPanel> (this), typed = typedName()] {
            if (safe == nullptr || safe->typedName() != typed || safe->lookedAtThis() || safe->waitingForDisk >= 4)
                return;
            const auto asked = safe->lookLater ([] (SaveProjectPanel& p, const Looked& answer) {
                --p.waitingForDisk;
                p.looked = answer;
                if (p.lookedAtThis())
                    p.updatePath();
            });
            safe->waitingForDisk += asked ? 1 : 0;
        });
    }
    bool typedPlaceOnly() const
    {
        const auto n = typedName();
        return typedPath (n) != juce::File() && (endsAsFolder (n) || (lookedAtThis() && looked.folder));
    }
    juce::File place() const
    {
        const auto path = typedPath (typedName());
        return path == juce::File() ? folder : typedPlaceOnly() ? path : path.getParentDirectory();
    }
    juce::String legalName() const
    {
        auto n = typedName();
        if (typedPlaceOnly()) // (the name offered there: the first that is free)
            n = lookedAtThis() ? looked.freeName : juce::String();
        else if (const auto path = typedPath (n); path != juce::File())
            n = path.hasFileExtension (ProjectFile::extension) ? path.getFileNameWithoutExtension() : path.getFileName();
        return fromStd (legalProjectName ((n.isEmpty() ? autoName : n).toStdString()));
    }
    juce::File projectFolder() const
    {
        // (a typed ".../Track/Track.lynx" is in its own folder already)
        const auto inIt = ! ownFolder.getToggleState() || (typedPath (typedName()) != juce::File() && place().getFileName() == legalName());
        return inIt ? place() : place().getChildFile (legalName());
    }
    juce::File targetFile() const { return projectFolder().getChildFile (legalName() + ProjectFile::extension); }

    // the name follows the location (and the folder switch) until the user types one of their own (FL: Project_N, the
    // first whose project folder is free)
    void refreshAutoName()
    {
        const auto typed = typedName();
        if (typed.isNotEmpty() && typed != autoName)
            return;
        autoName = fromStd (freeProjectName (folder.getFullPathName().toStdString(), setup.name.toStdString(), ownFolder.getToggleState(),
                                             ProjectFile::extension));
        name.setText (autoName, juce::dontSendNotification);
    }

    void updatePath()
    {
        refreshAutoName();
        askTheDisk();
        // FL shows the folder the project goes in, with a trailing separator ("...\Projects\Project_1\")
        location.setText (projectFolder().getFullPathName() + juce::File::getSeparatorString(), juce::dontSendNotification);
        location.setTooltip (targetFile().getFullPathName());
        const auto inFolder = ownFolder.getToggleState(); // (FL greys both without a project folder)
        copySamples.setEnabled (inFolder);
        createdFiles.setEnabled (inFolder);
        createdLabel.setEnabled (inFolder);
        save.setEnabled (legalName().isNotEmpty());
        // round 190zc-W (C-newProject 038e7a, UX-newProject-D01): a greyed Save says why
        save.setTooltip (legalName().isEmpty() ? tr ("Type a name for the project first.") : juce::String());
    }

    void setFolder (const juce::File& f)
    {
        folder = f;
        updatePath();
    }

    void pickFolder()
    {
        chooser = lynx::ui::makeFileChooser (tr ("Select a project folder..."), folder);
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                 [safe = juce::Component::SafePointer<SaveProjectPanel> (this)] (const juce::FileChooser& fc) {
                                     if (safe != nullptr && fc.getResult() != juce::File())
                                         safe->setFolder (fc.getResult());
                                 });
    }

    void showInfo (bool show)
    {
        infoShown = show;
        infoHeader.setOpen (show);
        for (auto* c : std::initializer_list<juce::Component*> { &titleLabel, &title, &authorLabel, &author, &urlLabel, &url, &genreLabel, &genre })
            c->setVisible (show);
        setSize (width, show ? openHeight : foldedHeight);
        if (show)
            title.grabKeyboardFocus();
    }

    void cancel() { closeToolWindowOf (*this); }

    // Save with a typed path: the disk is asked first, and a drive that does not answer in five seconds is said to be so
    void commit()
    {
        if (busy)
            return;
        if (typedPath (typedName()) == juce::File())
        {
            commitThere();
            return;
        }
        busy = true;
        const auto over = std::make_shared<bool> (false);
        const auto folder = typedPath (typedName()).getFullPathName();
        lookLater ([over] (SaveProjectPanel& p, const Looked& answer) {
            if (std::exchange (*over, true))
                return;
            p.busy = false;
            p.looked = answer;
            if (p.lookedAtThis()) // (not when something else was typed meanwhile)
                p.commitThere();
        });
        juce::Timer::callAfterDelay (5000, [safe = juce::Component::SafePointer<SaveProjectPanel> (this), over, folder] {
            if (std::exchange (*over, true) || safe == nullptr)
                return;
            safe->busy = false;
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                    tr ("{0} does not answer. Check the drive or the network, or choose another folder.", { folder }));
        });
    }

    void commitThere()
    {
        if (legalName().isEmpty() || busy)
            return;
        const auto file = targetFile();
        const auto dir = file.getParentDirectory();
        const juce::Component::SafePointer<SaveProjectPanel> safe (this);
        const auto go = [safe, file] {
            if (safe == nullptr)
                return;
            safe->busy = false;
            if (! file.getParentDirectory().isDirectory() && ! file.getParentDirectory().createDirectory())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                        tr ("Could not create the folder {0}", { file.getParentDirectory().getFullPathName() }) + "\n"
                                                            + tr ("Check that the place exists and is not read-only (or choose another folder), then save again."));
                return;
            }
            safe->finish (SaveProjectRequest::Kind::save, file);
        };
        const auto ask = [safe, go] (const juce::String& text) {
            safe->busy = true;
            safe->confirm (tr ("Save as"), text, [safe, go] (bool yes) {
                if (safe == nullptr)
                    return;
                safe->busy = false;
                if (yes)
                    go();
            });
        };
        if (dir.existsAsFile() || file.isDirectory()) // (a file where the folder goes, or a folder named like the project file)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                    tr ("{0} already exists. Choose another name or folder.",
                                                        { (dir.existsAsFile() ? dir : file).getFullPathName() }));
            return;
        }
        // FL's two questions before a name that is taken is used (TNewProjForm, round 190ue [STR])
        if (file.existsAsFile())
            ask (tr ("The selected project file already exists. Do you want to replace it?"));
        else if (ownFolder.getToggleState() && dir.isDirectory() && ! dir.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty())
            ask (tr ("The selected project folder is not empty. Do you want to use this folder as your project folder?"));
        else
            go();
    }

    void finish (SaveProjectRequest::Kind kind, const juce::File& file)
    {
        SaveProjectRequest r;
        r.kind = kind;
        r.file = file;
        r.ownFolder = ownFolder.getToggleState();
        r.copySamples = r.ownFolder && copySamples.getToggleState();
        r.createdFiles = r.ownFolder ? createdFiles.getSelectedId() - 1 : 2;
        r.info = setup.info;
        r.info.title = title.getText().trim().toStdString();
        r.info.author = author.getText().trim().toStdString();
        r.info.url = url.getText().trim().toStdString();
        r.info.genre = genre.getText().trim().toStdString();
        r.dontShowAgain = dontShow.getToggleState();
        auto callback = onDone;
        closeToolWindowOf (*this);
        if (callback)
            callback (r);
    }

    SaveProjectSetup setup;
    SaveProjectCallback onDone;
    SaveProjectConfirm confirm;
    juce::File folder;
    juce::String autoName;
    Looked looked;
    int waitingForDisk = 0;
    bool infoShown = false, busy = false;
    SectionTitle nameTitle;
    juce::Label nameLabel, locationLabel, location, createdLabel, titleLabel, authorLabel, urlLabel, genreLabel;
    juce::TextEditor name, title, author, url, genre;
    juce::TextButton autoButton { tr ("Auto") };
    IconButton browse { "browse", Icon::folder };
    juce::ToggleButton ownFolder, copySamples, dontShow;
    juce::ComboBox createdFiles;
    FoldHeader infoHeader;
    juce::TextButton skip, save, cancelButton;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace

void showSaveProjectDialog (SaveProjectSetup setup, SaveProjectCallback onDone)
{
    openToolWindow (std::make_unique<SaveProjectPanel> (std::move (setup), std::move (onDone), SaveProjectConfirm {}), tr ("Save as"),
                    "save-project");
}

std::unique_ptr<juce::Component> makeSaveProjectPanel (SaveProjectSetup setup, SaveProjectCallback onDone, SaveProjectConfirm confirm)
{
    return std::make_unique<SaveProjectPanel> (std::move (setup), std::move (onDone), std::move (confirm));
}
} // namespace lynx
