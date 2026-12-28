#include "ui/NewProjectDialog.h"
#include "platform/FileTypes.h" // (round 191t: openWithSystem)
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"
#include "platform/Paths.h"

#include "core/Preferences.h"
#include "core/SerialJobs.h"
#include "core/Templates.h"
#include "engine/AudioEngine.h" // round 190yw: flStudioAccess (FL's installed templates)
#include "engine/ProjectFile.h"
#include "ui/DiskQuestion.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/SaveProjectDialog.h" // (defaultProjectsFolder)
#include "ui/SettingsPages.h"
#include "ui/Theme.h"
#include "ui/TypedPath.h"
#include "ui/ToolWindow.h"

#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <mutex>

#include "core/LayoutStyle.h" // (round 190zp-B)
#include <utility>

namespace lynx
{
namespace
{
using namespace settingsui;

juce::File newProjectSettingsFile()
{
    return lynx::platform::settingsFile ("new-project.txt");
}

struct Remembered
{
    bool show = true;
    juce::String folder, author;
    bool ownFolder = true;
    juce::String defaultTemplate; // TemplateChoice::toText (issue #123)
    juce::String startupProject;  // startupProjectText ("" = the default template)
};

Remembered loadRemembered()
{
    Remembered r;
    const auto kv = prefs::parseKeyValues (safewrite::loadTextLatest (newProjectSettingsFile()).toStdString());
    auto get = [&kv] (const char* key) { const auto it = kv.find (key); return it == kv.end() ? juce::String() : lynx::utf8text::toJuce (it->second); };
    r.show = get ("show") != "0";
    r.folder = lynx::utf8text::toJuce (prefs::decodeSettingsPath (get ("folder").toStdString()));
    r.author = get ("author");
    r.ownFolder = get ("ownFolder") != "0";
    r.defaultTemplate = get ("defaultTemplate");
    r.startupProject = get ("startupProject");
    return r;
}

void saveRemembered (const Remembered& r)
{
    juce::String text;
    text << "show=" << (r.show ? 1 : 0) << "\nfolder=" << lynx::utf8text::toJuce (prefs::encodeSettingsPath (r.folder.toStdString()))
         << "\nauthor=" << r.author << "\nownFolder=" << (r.ownFolder ? 1 : 0) << "\n";
    if (r.defaultTemplate.isNotEmpty())
        text << "defaultTemplate=" << r.defaultTemplate << "\n";
    if (r.startupProject.isNotEmpty())
        text << "startupProject=" << r.startupProject << "\n";
    newProjectSettingsFile().getParentDirectory().createDirectory();
    safewrite::saveSetting (newProjectSettingsFile(), text);
}

// --- Round 190yw: templates in folders, .flp / .als templates, FL Studio's installed ones -------------------------------
TemplateImporter& templateImporter()
{
    static TemplateImporter importer;
    return importer;
}

// The template files under `folder` ('/'-separated paths relative to it, core/Templates.h isTemplateFile), sorted as the
// user's templates always were (by name, natural order; a template in a subfolder by its whole path).
std::atomic<bool> leavingTemplates { false }; // (round 192b: at exit a long read ends early)
std::vector<std::string> templatePathsIn (const juce::File& folder)
{
    std::vector<std::string> paths;
    if (folder == juce::File() || ! folder.isDirectory())
        return paths;
    std::function<void (const juce::File&, int)> collect = [&] (const juce::File& dir, int depth) {
        for (const auto& f : dir.findChildFiles (juce::File::findFiles, false))
        {
            const auto path = f.getRelativePathFrom (folder).replaceCharacter ('\\', '/').toStdString();
            if (isTemplateFile (path))
                paths.push_back (path);
        }
        if (depth >= 4 || paths.size() >= 2000 || leavingTemplates.load()) // (FL's own go 2 deep; a templates folder chosen far too high stays quick)
            return;
        for (const auto& sub : dir.findChildFiles (juce::File::findDirectories, false))
            if (! sub.getFileName().startsWithChar ('.') && ! sub.isSymbolicLink())
                collect (sub, depth + 1);
    };
    collect (folder, 0);
    std::sort (paths.begin(), paths.end(), [] (const std::string& a, const std::string& b) {
        return lynx::utf8text::toJuce (a).compareNatural (lynx::utf8text::toJuce (b)) < 0;
    });
    return paths;
}

TemplateNfo readTemplateNfo (const juce::File& nfoFile)
{
    juce::MemoryBlock data;
    if (! nfoFile.existsAsFile() || nfoFile.getSize() > 64 * 1024 || ! nfoFile.loadFileAsData (data))
        return {};
    return parseTemplateNfo (std::string (static_cast<const char*> (data.getData()), data.getSize()));
}


juce::File fileUnder (const juce::File& folder, const std::string& relativePath)
{
    if (folder == juce::File() || ! isSafeTemplatePath (relativePath))
        return {};
    return folder.getChildFile (lynx::utf8text::toJuce (relativePath).replaceCharacter ('/', juce::File::getSeparatorChar()));
}

// Round 192b: the templates and their .nfo texts as last read. The disk (a templates folder on a share, FL's own disk) is
// only asked on a thread of its own; the File menu, the search palette, Settings, the New project window and the start page
// list what is known here. Kept in the settings folder between starts, so the first list of a start is there at once.
struct KnownTemplates
{
    std::vector<std::pair<std::string, TemplateNfo>> user, fl; // (path under its folder, its .nfo)
    juce::String flFolder;                                     // the folder `fl` was read from

    const std::vector<std::pair<std::string, TemplateNfo>>& of (TemplateChoice::Kind kind) const { return kind == TemplateChoice::Kind::flStudio ? fl : user; }

    juce::String toText() const
    {
        const auto clean = [] (const std::string& t) { return lynx::utf8text::toJuce (t).replaceCharacters ("\t\r\n", "   "); };
        juce::String text ("LYNX templates 1\n");
        text << "folder\t" << flFolder << "\n";
        for (const auto* list : { &user, &fl })
            for (const auto& [path, nfo] : *list)
                text << (list == &user ? "user\t" : "fl\t") << clean (path) << "\t" << clean (nfo.title) << "\t" << clean (nfo.description) << "\n";
        return text;
    }
    static KnownTemplates parse (const juce::String& text)
    {
        KnownTemplates k;
        juce::StringArray lines;
        lines.addLines (text);
        for (const auto& line : lines)
        {
            const auto cells = juce::StringArray::fromTokens (line, "\t", {});
            if (cells.size() == 2 && cells[0] == "folder")
                k.flFolder = cells[1];
            else if (cells.size() == 4 && (cells[0] == "user" || cells[0] == "fl"))
            {
                TemplateNfo nfo;
                nfo.title = cells[2].toStdString();
                nfo.description = cells[3].toStdString();
                (cells[0] == "user" ? k.user : k.fl).push_back ({ cells[1].toStdString(), std::move (nfo) });
            }
        }
        return k;
    }
};

struct TemplateReader
{
    ~TemplateReader() { leavingTemplates = true; }

    KnownTemplates known;                 // message thread
    juce::String knownText;               // (its text: what a new answer is compared with)
    bool kept = false;                    // the app: remembered between starts
    bool reading = false, again = false;  // message thread
    juce::ChangeBroadcaster changed;
    std::mutex lock;                      // guards `answers`
    std::vector<KnownTemplates> answers;  // (the last one of a read: `last` counts)
    std::atomic<int> finished { 0 };
    int taken = 0, version = 0;
    SerialJobs jobs;                      // (last: gone first)
};
TemplateReader& templateReader()
{
    static TemplateReader r;
    return r;
}
juce::File knownTemplatesFile() { return lynx::platform::settingsFile ("templates-known.txt"); }

void takeTemplateAnswers()
{
    auto& r = templateReader();
    std::vector<KnownTemplates> answers;
    {
        const std::lock_guard<std::mutex> l (r.lock);
        answers.swap (r.answers);
    }
    if (! answers.empty())
        if (const auto text = answers.back().toText(); text != r.knownText)
        {
            r.known = std::move (answers.back());
            r.knownText = text;
            ++r.version;
            r.changed.sendSynchronousChangeMessage();
        }
    if (const auto finished = r.finished.load(); finished != r.taken)
    {
        r.taken = finished;
        r.reading = false;
        if (std::exchange (r.again, false))
            refreshTemplates();
    }
}

std::vector<std::pair<std::string, TemplateNfo>> readTemplatesIn (const juce::File& folder)
{
    std::vector<std::pair<std::string, TemplateNfo>> out;
    for (const auto& path : templatePathsIn (folder))
        out.push_back ({ path, leavingTemplates.load() ? TemplateNfo() : readTemplateNfo (fileUnder (folder, templateNfoPath (path))) });
    return out;
}

// A template file as a new song: a .lynx as saved, an .flp / .als (or another format File › Open reads) through its
// import; FL's plugin levels and a new project clock either way. nullopt when it can't be read.
std::optional<Song> songFromTemplateFile (const juce::File& file)
{
    juce::String error;
    std::optional<Song> song;
    if (file.hasFileExtension (juce::String (ProjectFile::extension).substring (1)))
        song = ProjectFile::load (file, error); // (a user's template stays as saved)
    else if (templateImporter())
        song = templateImporter() (file, error);
    if (! song)
        return std::nullopt;
    adoptFlPluginLevels (*song); // (round 190ad: FL's plugin levels, unless it holds plugins made under LYNX's)
    clearProjectClock (song->info); // (issue #240: but the new project starts now, its working time at 0:00:00)
    return song;
}

std::string& chosenStarterKit() // (round 190zp-B, 20e675)
{
    static std::string kit;
    return kit;
}

OfferedPlace& offeredPlace() // (round 192b, takeOfferedPlace)
{
    static OfferedPlace place;
    return place;
}

struct TemplateItem
{
    juce::String name, description;
    int builtIn = -2; // -1 = LYNX's default song, 0.. = makeTemplate(index), -2 = a user file, -3 = a starter kit (round 190zp-B)
    juce::File file;
    // round 190yw: the file's path under its templates folder ('/'; a user's own file: its name, as before), whether it
    // is one of FL Studio's installed templates, the folders it sits in ("Advanced › Electronic") and, for an .flp / .als,
    // the song its import made (picking a row reads the template for its tempo; Create then uses the same song)
    juce::String path;
    bool fl = false;
    juce::String category;
    std::shared_ptr<const Song> imported;
    std::string kitId; // (round 190zp-B: the starter kit's genre)

    TemplateChoice choice() const
    {
        TemplateChoice c;
        if (builtIn >= 0)
            c = { TemplateChoice::Kind::builtIn, templateNames()[(std::size_t) builtIn] };
        else if (builtIn == -2) // (the --snapshot samples have no file: their name stands for it)
            c = { fl ? TemplateChoice::Kind::flStudio : TemplateChoice::Kind::user,
                  path.isNotEmpty() ? path.toStdString() : file != juce::File() ? file.getFileName().toStdString() : (name + ProjectFile::extension).toStdString() };
        return c;
    }
};

const char* const builtInDescriptions[] = { TR_NOOP ("Nothing in the patterns"), TR_NOOP ("A four-on-the-floor beat to start from"),
                                            TR_NOOP ("140 BPM, fast hats and an 808 with glide"), TR_NOOP ("124 BPM house groove with bass") };
const char* const defaultDescription = TR_NOOP ("Drums and a synth on the first inserts, a limiter on Master");
// Round 190yw: the templates of one kind (the user's or FL's) as rows, in the order of the File menu's tree (each
// folder's subfolders first, then its own templates); the rows of the templates folder itself are sorted by name, as
// the user's templates always were. The .nfo's Description is the row's second line.
void addTemplateRows (std::vector<TemplateItem>& items, const std::vector<TemplateChoice>& choices, TemplateChoice::Kind kind)
{
    std::vector<std::string> paths;
    for (const auto& c : choices)
        if (c.kind == kind)
            paths.push_back (c.name);
    const auto fl = kind == TemplateChoice::Kind::flStudio;
    std::function<void (const TemplateTree&, const juce::String&, bool)> walk = [&] (const TemplateTree& node, const juce::String& category, bool top) {
        for (const auto& folder : node.folders)
        {
            const auto name = lynx::utf8text::toJuce (folder.name);
            walk (folder, category.isEmpty() ? name : category + juce::String (juce::CharPointer_UTF8 (" \xe2\x80\xba ")) + name, false);
        }
        std::vector<TemplateItem> level;
        for (const auto index : node.templates)
        {
            const TemplateChoice c { kind, paths[index] };
            const auto nfo = templateNfoOf (c);
            TemplateItem item;
            item.name = templateChoiceName (c);
            item.description = ! nfo.description.empty() ? lynx::utf8text::toJuce (nfo.description) : fl ? tr ("Template") : tr ("Your template");
            item.builtIn = -2;
            item.file = templateFileOf (c);
            item.path = lynx::utf8text::toJuce (c.name);
            item.fl = fl;
            item.category = category;
            level.push_back (std::move (item));
        }
        if (top && ! fl)
            std::stable_sort (level.begin(), level.end(), [] (const TemplateItem& a, const TemplateItem& b) { return a.name.compareNatural (b.name) < 0; });
        for (auto& item : level)
            items.push_back (std::move (item));
    };
    walk (templateTree (paths), {}, true);
}

std::vector<TemplateItem> templateItems (bool sample)
{
    std::vector<TemplateItem> items;
    items.push_back ({ tr ("Default"), tr (defaultDescription), -1, {} });
    const auto names = templateNames();
    for (int i = 0; i < (int) names.size(); ++i)
        items.push_back ({ tr (lynx::utf8text::toJuce (names[(std::size_t) i])), i < 4 ? tr (builtInDescriptions[i]) : juce::String(), i, {} });

    // round 190zp-B (20e675): BandLab's Sampler starter kits as templates, in the Simple layout only
    if (layoutstyle::current() == layoutstyle::Style::simple && starterKitTemplates)
        for (const auto& [id, label] : starterKitTemplates())
        {
            TemplateItem kit { tr ("Starter kit: {0}", { label }), tr ("A Sampler track with 16 sounds of this genre on its pads"), -3, {} };
            kit.kitId = id;
            items.push_back (std::move (kit));
        }

    if (sample)
    {
        items.push_back ({ "Night Drive kit", tr ("Your template"), -2, juce::File() });
        items.push_back ({ "Vocal session", tr ("Your template"), -2, juce::File() });
        return items;
    }

    // round 190yw: the user's templates in subfolders and the .flp / .als ones too, then FL Studio's installed templates
    const auto choices = availableTemplates (true);
    addTemplateRows (items, choices, TemplateChoice::Kind::user);
    addTemplateRows (items, choices, TemplateChoice::Kind::flStudio);
    return items;
}

class TemplateList final : public juce::ListBox,
                           private juce::ListBoxModel
{
public:
    std::vector<TemplateItem> items;
    std::function<void()> onPick;
    std::function<void()> onActivate; // Enter or a double click on a template: create the project (round 170h)
    std::function<void (int)> onMenu; // a right-click on a template (issue #123: "Use as default template")
    TemplateChoice defaultChoice;     // the row drawn with the "Default" mark

    TemplateList()
    {
        setModel (this);
        setRowHeight (40);
        setColour (juce::ListBox::backgroundColourId, theme::colour::bg0);
        setColour (juce::ListBox::outlineColourId, theme::colour::border);
        setOutlineThickness (1);
    }

    // issue #182: typing jumps to the template whose name starts with it (JUCE fix 37 reads the names)
    juce::String getNameForRow (int row) override { return juce::isPositiveAndBelow (row, (int) items.size()) ? items[(std::size_t) row].name : juce::String(); }
    int getNumRows() override { return (int) items.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (row < 0 || row >= (int) items.size())
            return;
        const auto& item = items[(std::size_t) row];
        if (selected)
        {
            g.setColour (theme::colour::accentMuted);
            g.fillRect (0, 0, width, height);
            g.setColour (theme::colour::accent);
            g.fillRect (0, 0, 3, height);
        }
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::body, true));
        auto nameWidth = width - 20;
        if (item.builtIn != -3 && item.choice() == defaultChoice) // issue #123: the template LYNX opens at start-up and with File › New
        {
            const auto mark = tr ("Default template");
            g.setFont (theme::font (theme::type::small, true));
            const auto markWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), mark)) + 12;
            const auto r = juce::Rectangle<int> (width - 8 - markWidth, 5, markWidth, 15);
            g.setColour (theme::colour::accent.withAlpha (theme::alpha::tint));
            g.fillRoundedRectangle (r.toFloat(), 3.0f);
            // (round 190oo WG-10: the accent's light ink on the tint; the accent itself was 3.1:1. Round 190zc-W, C-newProject 3a31d1
            // / #454: from the theme's accent and text, not a fixed pink: the accent moved towards the text colour until it reads
            // 4.5:1 on the tint, so every theme and accent gets its own)
            const auto tint = theme::colour::bg1.overlaidWith (theme::colour::accent.withAlpha (theme::alpha::tint));
            auto ink = theme::colour::accent;
            for (auto t = 0.3f; t <= 1.0f && theme::contrast (ink, tint) < 4.5f; t += 0.1f)
                ink = theme::colour::accent.interpolatedWith (theme::colour::textPrimary, t);
            g.setColour (ink);
            g.drawText (mark, r, juce::Justification::centred, false);
            nameWidth -= markWidth + 6;
            g.setFont (theme::font (theme::type::body, true));
        }
        else if (item.category.isNotEmpty()) // round 190yw: the folders the template sits in (FL's categories), at the right
        {
            g.setFont (theme::font (theme::type::small));
            const auto textWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), item.category)) + 2;
            const auto categoryWidth = juce::jmin (textWidth, (width - 20) * 2 / 5);
            g.setColour (theme::colour::textDisabled);
            g.drawText (item.category, width - 8 - categoryWidth, 4, categoryWidth, 18, juce::Justification::centredRight, true);
            nameWidth -= categoryWidth + 6;
            g.setFont (theme::font (theme::type::body, true));
        }
        g.setColour (theme::colour::textPrimary);
        g.drawText (item.name, 12, 4, nameWidth, 18, juce::Justification::centredLeft, true);
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::small));
        g.drawText (item.description, 12, 21, width - 20, 15, juce::Justification::centredLeft, true);
        // the line between the built-in templates and the user's (round 190yw: and between the user's and FL Studio's)
        if (row + 1 < (int) items.size()
            && ((item.builtIn != -2 && items[(std::size_t) row + 1].builtIn == -2) || (item.builtIn == -2 && item.fl != items[(std::size_t) row + 1].fl)))
        {
            g.setColour (theme::colour::borderStrong);
            g.fillRect (8, height - 1, width - 16, 1);
        }
    }

    void selectedRowsChanged (int) override
    {
        if (onPick)
            onPick();
    }

    // round 190qw (design190oj WG-9): the description is cut to one line in the 240 px list (en: "...on the first inserts, a
    // lim..."; de: three cut): its whole text as the row's tooltip
    juce::String getTooltipForRow (int row) override
    {
        if (row < 0 || row >= (int) items.size() || items[(std::size_t) row].description.isEmpty())
            return {};
        const auto& item = items[(std::size_t) row];
        return item.category.isNotEmpty() ? item.category + "\n" + item.description : item.description; // (round 190yw)
    }

    void returnKeyPressed (int) override
    {
        if (onActivate)
            onActivate();
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onMenu)
            onMenu (row);
    }

    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override
    {
        if (onActivate)
            onActivate();
    }
};

class NewProjectPanel final : public juce::Component, private juce::ChangeListener
{
public:
    ~NewProjectPanel() override { templatesChanged().removeChangeListener (this); }

    NewProjectPanel (NewProjectCallback callback, bool persistentState)
        : onCreate (std::move (callback)),
          persistent (persistentState)
    {
        const auto remembered = persistent ? loadRemembered() : Remembered { true, "C:/Users/me/Music/LYNX Projects", "Me", true };

        for (auto* t : { &templateTitle, &nameTitle, &timeTitle, &infoTitle })
            addAndMakeVisible (t);
        templateTitle.setText (tr ("Template"));
        nameTitle.setText (tr ("Name and location"));
        timeTitle.setText (tr ("Time settings"));
        infoTitle.setText (tr ("Information"));

        templates.items = templateItems (! persistent);
        templates.defaultChoice = persistent ? defaultTemplate() : TemplateChoice { TemplateChoice::Kind::user, "Vocal session.lynx" };
        templates.updateContent();
        templates.selectRow (0);
        for (int i = 0; i < (int) templates.items.size(); ++i) // the default template is the one picked first (issue #123)
            if (templates.items[(std::size_t) i].choice() == templates.defaultChoice)
                templates.selectRow (i);
        if (persistent)
            templatesChanged().addChangeListener (this); // (round 192b: the folder said something else than the last known list)
        templates.onPick = [this] { templateChosen(); };
        templates.onMenu = [this] (int row) { templateMenu (row); };
        templates.onActivate = [this] { createProject(); };
        addAndMakeVisible (templates);
        // (round 190yw: .flp and .als files and subfolders too; FL Studio's installed templates follow the user's)
        templatesFolder.setTooltip (tr ("Templates are the .lynx, .flp and .als projects in this folder and its subfolders (File › Save as template... puts one there)"));
        templatesFolder.onClick = [] {
            userTemplatesFolder().createDirectory();
            lynx::openWithSystem (userTemplatesFolder());
        };
        addAndMakeVisible (templatesFolder);

        auto label = [this] (juce::Label& l, const juce::String& text) {
            styleLabel (l, text);
            addAndMakeVisible (l);
        };
        auto editor = [this] (juce::TextEditor& e, const juce::String& placeholder = {}) {
            styleEditor (e);
            e.onReturnKey = [this] { if (persistent) createProject(); }; // Enter = Create (round 170h)
            e.setTextToShowWhenEmpty (placeholder, theme::colour::textDisabled);
            addAndMakeVisible (e);
        };

        label (nameLabel, tr ("Name"));
        editor (name, tr ("Untitled"));
        name.onTextChange = [this] { updatePath(); };
        label (folderLabel, tr ("Folder"));
        folder = juce::File::isAbsolutePath (remembered.folder) ? juce::File (remembered.folder)
                                                                 : defaultProjectsFolder(); // (round 192b: where the first save puts projects too; it was Documents/LYNX Projects)
        usersFolder = persistent && juce::File::isAbsolutePath (remembered.folder); // (chosen the last time)
        if (! persistent)
            folderText = remembered.folder;
        folderValue.setFont (theme::font (theme::type::body));
        folderValue.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        folderValue.setColour (juce::Label::backgroundColourId, theme::colour::bg0);
        folderValue.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (folderValue);
        chooseFolder.onClick = [this] { pickFolder(); };
        addAndMakeVisible (chooseFolder);
        saveNow.setButtonText (tr ("Save it there now"));
        saveNow.setTooltip (tr ("Off: the project opens unsaved and asks where to go when you first save"));
        saveNow.setToggleState (persistent ? remembered.folder.isNotEmpty() : true, juce::dontSendNotification);
        saveNow.onClick = [this] { updatePath(); };
        addAndMakeVisible (saveNow);
        ownFolder.setButtonText (tr ("Create a folder for the project"));
        ownFolder.setToggleState (remembered.ownFolder, juce::dontSendNotification);
        ownFolder.onClick = [this] { updatePath(); };
        addAndMakeVisible (ownFolder);
        pathNote.setFont (theme::font (theme::type::small));
        pathNote.setColour (juce::Label::textColourId, theme::colour::textDisabled);
        pathNote.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (pathNote);

        label (tempoLabel, tr ("Tempo"));
        tempo.setSliderStyle (juce::Slider::IncDecButtons);
        tempo.setRange (10.0, 522.0, 1.0);
        tempo.setTextValueSuffix (" BPM");
        tempo.setIncDecButtonsMode (juce::Slider::incDecButtonsDraggable_Vertical);
        tempo.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 90, 26);
        addAndMakeVisible (tempo);
        label (meterLabel, tr ("Time signature"));
        for (int i = 1; i <= 16; ++i)
            meter.addItem (juce::String (i) + "/4", i);
        addAndMakeVisible (meter);

        label (titleLabel, tr ("Title"));
        editor (title, tr ("same as the name"));
        label (authorLabel, tr ("Author"));
        editor (author);
        author.setText (remembered.author, false);
        label (genreLabel, tr ("Genre"));
        editor (genre);
        label (urlLabel, tr ("Web link"));
        editor (url, "https://");

        dontShow.setButtonText (tr ("Don't show this window for File › New"));
        dontShow.setTooltip (tr ("File › New then starts the default project at once; this window stays in File › New project..."));
        dontShow.setToggleState (! remembered.show, juce::dontSendNotification);
        addAndMakeVisible (dontShow);

        create.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        create.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        create.onClick = [this] { createProject(); };
        cancel.onClick = [this] { closeToolWindowOf (*this); };
        addAndMakeVisible (create);
        addAndMakeVisible (cancel);

        if (! persistent)
        {
            name.setText ("Night Drive", false);
            genre.setText ("Synthwave", false);
            templates.selectRow (2);
        }
        else
        {
            // the name is filled in for you, as FL 2026's Save as window does: "Project_1", "Project_2"... (round 190qj; a
            // folder or project file already there takes the next name instead of an "already exists" error)
            refreshAutoName();
        }
        templateChosen();
        setSize (700, 540);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16, 12);
        auto bottom = area.removeFromBottom (32);
        cancel.setBounds (bottom.removeFromRight (96));
        bottom.removeFromRight (8);
        create.setBounds (bottom.removeFromRight (128));
        dontShow.setBounds (bottom.removeFromLeft (360));
        area.removeFromBottom (10);

        auto left = area.removeFromLeft (240);
        area.removeFromLeft (20);
        templateTitle.setBounds (left.removeFromTop (26));
        left.removeFromTop (8);
        templatesFolder.setBounds (left.removeFromBottom (28));
        left.removeFromBottom (8);
        templates.setBounds (left);

        constexpr int labelWidth = 104, rowHeight = 26, gap = 6;
        auto row = [&] (juce::Label& l, juce::Component& c) {
            auto r = area.removeFromTop (rowHeight);
            l.setBounds (r.removeFromLeft (labelWidth));
            c.setBounds (r);
            area.removeFromTop (gap);
        };

        nameTitle.setBounds (area.removeFromTop (26));
        area.removeFromTop (8);
        row (nameLabel, name);
        {
            auto r = area.removeFromTop (rowHeight);
            folderLabel.setBounds (r.removeFromLeft (labelWidth));
            chooseFolder.setBounds (r.removeFromRight (90));
            r.removeFromRight (6);
            folderValue.setBounds (r);
            area.removeFromTop (gap);
        }
        auto toggles = area.removeFromTop (22).withTrimmedLeft (labelWidth);
        saveNow.setBounds (toggles.removeFromLeft (toggles.getWidth() / 2 - 10));
        ownFolder.setBounds (toggles);
        pathNote.setBounds (area.removeFromTop (18).withTrimmedLeft (labelWidth));
        area.removeFromTop (6);

        timeTitle.setBounds (area.removeFromTop (26));
        area.removeFromTop (8);
        {
            auto r = area.removeFromTop (rowHeight);
            tempoLabel.setBounds (r.removeFromLeft (labelWidth));
            tempo.setBounds (r.removeFromLeft (150));
            area.removeFromTop (gap);
            r = area.removeFromTop (rowHeight);
            meterLabel.setBounds (r.removeFromLeft (labelWidth));
            meter.setBounds (r.removeFromLeft (150));
            area.removeFromTop (gap + 4);
        }

        infoTitle.setBounds (area.removeFromTop (26));
        area.removeFromTop (8);
        row (titleLabel, title);
        row (authorLabel, author);
        row (genreLabel, genre);
        row (urlLabel, url);
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    // round 170h: Enter creates the project (the dialog's default button), wherever the focus is in it; before, Enter
    // went on to the main window's shortcuts (it maximised the Playlist behind the dialog) and nothing was created
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::returnKey && persistent)
        {
            createProject();
            return true;
        }
        return false;
    }

    // the template list takes the keyboard focus when the dialog opens, so Enter and the arrow keys work at once
    void parentHierarchyChanged() override
    {
        if (persistent)
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (&templates)] {
                if (auto* list = safe.getComponent(); list != nullptr && list->isShowing())
                    list->grabKeyboardFocus();
            });
    }

private:
    void templateMenu (int row)
    {
        if (! persistent || row < 0 || row >= (int) templates.items.size())
            return;
        const auto choice = templates.items[(std::size_t) row].choice();
        juce::PopupMenu menu;
        menu.addItem (tr ("Use as default template"), true, choice == templates.defaultChoice, [this, choice] {
            setDefaultTemplate (choice);
            templates.defaultChoice = choice;
            templates.repaint();
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&templates).withMousePosition());
    }

    // round 192b: the templates as the folders have them now; the row picked stays picked, the fields stay as typed
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto row = templates.getSelectedRow();
        const auto picked = juce::isPositiveAndBelow (row, (int) templates.items.size()) ? std::optional (templates.items[(std::size_t) row]) : std::nullopt;
        const juce::ScopedValueSetter<std::function<void()>> quiet (templates.onPick, nullptr);
        templates.items = templateItems (false);
        templates.updateContent();
        for (int i = 0; picked && i < (int) templates.items.size(); ++i)
            if (const auto& item = templates.items[(std::size_t) i]; item.choice() == picked->choice() && item.builtIn == picked->builtIn && item.kitId == picked->kitId)
                templates.selectRow (i, true);
        templates.repaint();
    }

    void templateChosen()
    {
        const auto row = templates.getSelectedRow();
        if (row < 0 || row >= (int) templates.items.size())
            return;
        const auto song = makeSong (templates.items[(std::size_t) row]);
        tempo.setValue (song.bpm, juce::dontSendNotification);
        meter.setSelectedId (juce::jlimit (1, 16, song.beatsPerBar), juce::dontSendNotification);
        updatePath();
    }

    Song makeSong (TemplateItem& item) const
    {
        if (item.builtIn >= -1) // LYNX's own templates follow Options › Mixer (round 163); a user's template stays as saved
            return makeNewProject (item.builtIn);
        if (item.builtIn == -3) // (round 190zp-B: a starter kit = LYNX's default song, the kit's track added after it opens)
            return makeNewProject (-1);
        // round 190yw (J-templates:6.0:0b5853): an FL project or a Live set as a template is imported as File › Open
        // imports it, once: picking the row reads it for its tempo, Create uses the same song
        if (! item.file.hasFileExtension (juce::String (ProjectFile::extension).substring (1)) && item.file.existsAsFile())
        {
            if (item.imported == nullptr)
                if (auto song = songFromTemplateFile (item.file))
                    item.imported = std::make_shared<const Song> (std::move (*song));
            if (item.imported != nullptr)
                return *item.imported;
            return makeNewProject();
        }
        juce::String error;
        if (auto song = ProjectFile::load (item.file, error))
        {
            adoptFlPluginLevels (*song); // (round 190ad: FL's plugin levels, unless it holds plugins made under LYNX's)
            clearProjectClock (song->info); // (issue #240: a new project, dated now, working time from 0:00:00)
            return std::move (*song);
        }
        return makeNewProject();
    }

    NewProjectSetup setup() const
    {
        NewProjectSetup s;
        s.name = name.getText().trim().toStdString();
        s.folder = saveNow.getToggleState() ? (folderText.isNotEmpty() ? folderText : folder.getFullPathName()).toStdString() : std::string();
        s.ownFolder = ownFolder.getToggleState();
        s.bpm = tempo.getValue();
        s.beatsPerBar = meter.getSelectedId();
        s.info.title = title.getText().trim().toStdString();
        s.info.author = author.getText().trim().toStdString();
        s.info.genre = genre.getText().trim().toStdString();
        s.info.url = url.getText().trim().toStdString();
        return s;
    }

    // FL's filled-in name (round 190qj): "Project_N" for the folder chosen; it follows the folder until the user types a
    // name of their own
    juce::String autoName;
    juce::String nameBase() const { return name.getText().trim() == autoName ? juce::String() : name.getText().trim(); }
    void refreshAutoName()
    {
        auto s = setup();
        const auto next = lynx::utf8text::toJuce (freeProjectName (s.folder, {}, s.ownFolder, ProjectFile::extension));
        if (autoName.isNotEmpty() && name.getText().trim() != autoName)
            return; // (the user's own name)
        autoName = next;
        name.setText (autoName, juce::dontSendNotification);
    }

    // Round 192b: a whole path typed as the name (ui/TypedPath.h) is the place and the name; it became a project called "_home_me_Songs_Track" in the folder
    // above. `folderThere`: it is a folder that is there (the disk's answer, asked when the project is made), so it is the place alone.
    struct Typed
    {
        juce::File place;  // invalid: only a name
        juce::String name; // empty: "Project_N"
    };
    static Typed typedPlace (const juce::String& typed, bool folderThere = false)
    {
        const auto path = lynx::ui::typedPath (typed);
        if (path == juce::File() || folderThere || lynx::ui::endsAsFolder (typed))
            return { path, {} };
        return { path.getParentDirectory(), path.hasFileExtension (ProjectFile::extension) ? path.getFileNameWithoutExtension() : path.getFileName() };
    }
    static void putThere (NewProjectSetup& s, const Typed& there)
    {
        if (! s.folder.empty())
            s.folder = there.place.getFullPathName().toStdString();
        s.name = there.name.toStdString();
        if (there.name.isNotEmpty() && there.place.getFileName() == lynx::utf8text::toJuce (legalProjectName (s.name))) // (".../Track/Track.lynx": in its own folder already)
            s.ownFolder = false;
    }

    void updatePath()
    {
        if (persistent)
            refreshAutoName();
        ownFolder.setEnabled (saveNow.getToggleState());
        const auto there = typedPlace (nameBase());
        const auto typed = there.place != juce::File();
        folderValue.setText ("  " + (typed ? there.place.getFullPathName() : folderText.isNotEmpty() ? folderText : folder.getFullPathName()), juce::dontSendNotification);
        auto shown = setup();
        if (typed) // (the disk is not asked while a path is typed: a drive that is gone never answers. Where that name is taken the project gets the next free one)
            putThere (shown, there);
        else
            shown.name = freeProjectName (shown.folder, nameBase().toStdString(), shown.ownFolder, ProjectFile::extension);
        const auto path = newProjectPath (shown, ProjectFile::extension);
        pathNote.setText (path.empty() ? unsavedNote() : lynx::utf8text::toJuce (path).replaceCharacter ('/', juce::File::getSeparatorChar()),
                          juce::dontSendNotification);
        create.setEnabled (true);
    }

    // with the tick off, the first File › Save offers the folder the user chose here
    bool usersFolder = false;
    bool offersFolder() const { return ! saveNow.getToggleState() && (usersFolder || typedPlace (nameBase()).place != juce::File()); }

    juce::String unsavedNote() const
    {
        if (! offersFolder())
            return tr ("Not saved until you choose File › Save");
        return firstSaveMakesFolder != nullptr && firstSaveMakesFolder() ? tr ("Saved here in its own folder when you choose File › Save")
                                                                         : tr ("Saved in this folder when you choose File › Save");
    }

    void pickFolder()
    {
        chooser = lynx::ui::makeFileChooser (tr ("Folder for the project"), folder);
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File())
                return;
            folder = fc.getResult();
            usersFolder = true;
            folderText = {};
            // (round 192b, Discussion #601: "Save it there now" stays as the user has it. It was switched on here and remembered, so every
            // later new project was saved at once, still empty)
            updatePath();
        });
    }

    // With a typed path the disk is asked on another thread first, and a drive that does not answer in five seconds is said to be so (as in the Save as window; ui/DiskQuestion.h: one question per disk at most, however often Create is pressed)
    void createProject()
    {
        const auto typed = nameBase();
        if (busy)
            return;
        if (lynx::ui::typedPath (typed) == juce::File())
        {
            createThere ({}, setup());
            return;
        }
        busy = true;
        struct Looked
        {
            Typed there;
            NewProjectSetup made; // (its folder, name and ownFolder)
        };
        const auto now = setup();
        const auto key = "new project\n" + typed + "\n" + lynx::utf8text::toJuce (now.folder) + (now.ownFolder ? "\n1" : "\n0");
        const juce::Component::SafePointer<NewProjectPanel> safe (this);
        lynx::ui::askTheDisk<Looked> (*this, lynx::ui::typedPath (typed), key, 5000,
                                      [typed, folder = now.folder, own = now.ownFolder] (const std::function<void()>& answered) {
                                          Looked l { typedPlace (typed, lynx::ui::typedPath (typed).isDirectory()), {} };
                                          answered();
                                          l.made.folder = folder;
                                          l.made.ownFolder = own;
                                          putThere (l.made, l.there);
                                          l.made.name = freeProjectName (l.made.folder, l.made.name, l.made.ownFolder, ProjectFile::extension);
                                          return l;
                                      },
                                      [] { return true; },
                                      [safe, typed] (std::optional<Looked> looked) {
                                          if (safe == nullptr)
                                              return;
                                          safe->busy = false;
                                          if (! looked)
                                          {
                                              juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("New project"),
                                                                                      tr ("{0} does not answer. Check the drive or the network, or choose another folder.",
                                                                                          { typedPlace (typed).place.getFullPathName() }));
                                              return;
                                          }
                                          auto s = safe->setup();
                                          if (safe->nameBase() != typed || s.folder.empty() != looked->made.folder.empty()) // (something else was typed or ticked meanwhile)
                                              return;
                                          s.folder = looked->made.folder;
                                          s.name = looked->made.name;
                                          s.ownFolder = looked->made.ownFolder;
                                          safe->createThere (looked->there, s);
                                      });
    }
    bool busy = false;

    // `there`: the typed place, `s` is made for it then
    void createThere (const Typed& there, NewProjectSetup s)
    {
        const auto row = templates.getSelectedRow();
        if (row < 0 || row >= (int) templates.items.size())
            return;
        const auto typed = there.place != juce::File();
        if (! typed)
            s.name = freeProjectName (s.folder, nameBase().toStdString(), s.ownFolder, ProjectFile::extension); // (never "already exists")
        auto song = makeSong (templates.items[(std::size_t) row]);
        applySetup (song, s);
        if (s.info.title.empty() && (typed ? there.name : nameBase()).isEmpty()) // (FL: a filled-in name is no title)
            song.info.title.clear();

        juce::File file;
        if (const auto path = newProjectPath (s, ProjectFile::extension); ! path.empty())
        {
            file = juce::File (lynx::utf8text::toJuce (path).replaceCharacter ('/', juce::File::getSeparatorChar()));
            if (file.existsAsFile())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("New project"),
                                                        tr ("{0} already exists. Choose another name or folder.", { file.getFullPathName() }));
                return;
            }
        }

        if (persistent)
            saveRemembered ({ ! dontShow.getToggleState(), saveNow.getToggleState() ? folder.getFullPathName() : juce::String(), author.getText().trim(),
                              ownFolder.getToggleState(), loadRemembered().defaultTemplate, loadRemembered().startupProject });

        chosenStarterKit() = templates.items[(std::size_t) row].builtIn == -3 ? templates.items[(std::size_t) row].kitId : std::string(); // (round 190zp-B)
        offeredPlace() = offersFolder() ? OfferedPlace { typed ? there.place : folder, typed ? there.name : nameBase() } : OfferedPlace();
        auto callback = onCreate;
        closeToolWindowOf (*this); // deletes this panel
        if (callback)
            callback (std::move (song), file);
    }

    NewProjectCallback onCreate;
    bool persistent = true;
    juce::File folder;
    juce::String folderText; // snapshot mode: a fixed path to show
    SectionTitle templateTitle, nameTitle, timeTitle, infoTitle;
    TemplateList templates;
    juce::TextButton templatesFolder { tr ("Open the templates folder") };
    juce::Label nameLabel, folderLabel, folderValue, pathNote, tempoLabel, meterLabel, titleLabel, authorLabel, genreLabel, urlLabel;
    juce::TextEditor name, title, author, genre, url;
    juce::TextButton chooseFolder { tr ("Choose...") };
    juce::ToggleButton saveNow, ownFolder, dontShow;
    juce::Slider tempo;
    juce::ComboBox meter;
    juce::TextButton create { tr ("Create") }, cancel { tr ("Cancel") };
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace

juce::File defaultTemplatesFolder()
{
    return lynx::platform::documentsFolder().getChildFile ("LYNX/Templates");
}

juce::String chosenTemplatesFolder()
{
    return lynx::safewrite::loadTextLatest (lynx::platform::settingsFile ("templates-folder.txt")).trim();
}

void setTemplatesFolder (const juce::String& path)
{
    const auto file = lynx::platform::settingsFile ("templates-folder.txt");
    if (path.trim().isEmpty())
        lynx::safewrite::removeSetting (file);
    else
        lynx::safewrite::saveSetting (file, path.trim());
    refreshTemplates(); // (round 192b)
}

juce::File userTemplatesFolder()
{
    // (issue #406, round 190vm: a chosen folder; a relative or unusable text falls back to the default)
    if (const auto chosen = chosenTemplatesFolder(); chosen.isNotEmpty() && juce::File::isAbsolutePath (chosen))
        return juce::File (chosen);
    return defaultTemplatesFolder();
}

juce::File templateFileOf (const TemplateChoice& choice)
{
    if (choice.kind == TemplateChoice::Kind::user && choice.name.find ('/') == std::string::npos)
        return userTemplatesFolder().getChildFile (lynx::utf8text::toJuce (choice.name)); // (a file of the folder itself, as before)
    if (choice.kind == TemplateChoice::Kind::user) // (round 190yw: in a subfolder)
        return fileUnder (userTemplatesFolder(), choice.name);
    if (choice.kind == TemplateChoice::Kind::flStudio) // (round 190yw: one of FL Studio's)
        return fileUnder (flStudioTemplatesFolder(), choice.name);
    return {};
}

juce::File flStudioTemplatesFolder()
{
    // (FL 2026: <install>/Data/Templates; FlPathRoots::data is %FLStudioData%, the installation's Data folder)
    const auto data = lynx::utf8text::toJuce (flStudioAccess().roots.data);
    if (data.isEmpty() || ! juce::File::isAbsolutePath (data))
        return {};
    const auto folder = juce::File (data).getChildFile ("Templates");
    return folder.isDirectory() ? folder : juce::File();
}

void setTemplateImporter (TemplateImporter importer)
{
    templateImporter() = std::move (importer);
}

TemplateNfo templateNfoOf (const TemplateChoice& choice)
{
    if (choice.kind == TemplateChoice::Kind::flStudio || choice.kind == TemplateChoice::Kind::user) // (round 192b: as last read)
        for (const auto& [path, nfo] : templateReader().known.of (choice.kind))
            if (path == choice.name)
                return nfo;
    return {};
}

void addTemplateTree (juce::PopupMenu& menu, const std::vector<TemplateChoice>& choices, TemplateChoice::Kind kind,
                      const std::function<void (juce::PopupMenu&, std::size_t index)>& addItem)
{
    std::vector<std::string> paths;
    std::vector<std::size_t> indexOf;
    for (std::size_t i = 0; i < choices.size(); ++i)
        if (choices[i].kind == kind)
        {
            paths.push_back (choices[i].name);
            indexOf.push_back (i);
        }
    // FL's File › New from template (fl-03c): the categories as submenus first, then the templates of that level
    std::function<void (juce::PopupMenu&, const TemplateTree&)> add = [&] (juce::PopupMenu& m, const TemplateTree& node) {
        for (const auto& folder : node.folders)
        {
            juce::PopupMenu sub;
            add (sub, folder);
            m.addSubMenu (lynx::utf8text::toJuce (folder.name), sub);
        }
        for (const auto index : node.templates)
            addItem (m, indexOf[index]);
    };
    add (menu, templateTree (paths));
}

bool newProjectDialogEnabled()
{
    return loadRemembered().show;
}

TemplateChoice defaultTemplate()
{
    return TemplateChoice::parse (loadRemembered().defaultTemplate.toStdString());
}

void setDefaultTemplate (const TemplateChoice& choice)
{
    auto r = loadRemembered();
    r.defaultTemplate = lynx::utf8text::toJuce (choice.toText());
    saveRemembered (r);
}

StartupProject startupProject()
{
    return parseStartupProject (loadRemembered().startupProject.toStdString());
}

void setStartupProject (StartupProject choice)
{
    auto r = loadRemembered();
    r.startupProject = choice == StartupProject::defaultTemplate ? juce::String() : juce::String (startupProjectText (choice));
    saveRemembered (r);
}

void refreshTemplates()
{
    auto& r = templateReader();
    if (r.reading)
    {
        r.again = true; // (a file saved while a read runs is in the next one)
        return;
    }
    r.reading = true;
    // (FL's folder as LYNX's settings name it; whether it is there is asked on the reader's thread)
    const auto data = lynx::utf8text::toJuce (flStudioAccess().roots.data);
    const auto fl = data.isEmpty() || ! juce::File::isAbsolutePath (data) ? juce::File() : juce::File (data).getChildFile ("Templates");
    // FL's installed templates never change while LYNX runs: read once, again only when the FL folder changes
    static juce::String flRead ("-");
    const auto readFl = std::exchange (flRead, fl.getFullPathName()) != fl.getFullPathName();
    auto next = r.known;
    r.jobs.post ([&r, next = std::move (next), fl, readFl, kept = r.kept, before = r.knownText]() mutable {
        const auto answer = [&r] (const KnownTemplates& k) {
            {
                const std::lock_guard<std::mutex> l (r.lock);
                r.answers.push_back (k);
            }
            juce::MessageManager::callAsync ([] { takeTemplateAnswers(); });
        };
        next.user = readTemplatesIn (userTemplatesFolder());
        if (next.flFolder != fl.getFullPathName())
            next.fl.clear();
        next.flFolder = fl.getFullPathName();
        if (readFl)
        {
            answer (next); // (the user's own do not wait for FL's)
            next.fl = readTemplatesIn (fl);
        }
        if (kept && next.toText() != before && ! leavingTemplates.load())
            safewrite::replaceWithText (knownTemplatesFile(), next.toText());
        ++r.finished;
        answer (next);
    });
}

void startTemplates (bool keep)
{
    auto& r = templateReader();
    if (keep && ! std::exchange (r.kept, true) && r.knownText.isEmpty())
    {
        r.known = KnownTemplates::parse (knownTemplatesFile().loadFileAsString());
        r.knownText = r.known.toText();
    }
    refreshTemplates();
}

juce::ChangeBroadcaster& templatesChanged() { return templateReader().changed; }

int templatesVersion() { return templateReader().version; }

void waitForTemplates()
{
    auto& r = templateReader();
    refreshTemplates();
    do
    {
        r.jobs.waitIdle();
        takeTemplateAnswers();
    } while (r.reading);
}

std::vector<TemplateChoice> availableTemplates (bool withFlStudio)
{
    std::vector<TemplateChoice> out;
    out.push_back ({});
    for (const auto& name : templateNames())
        out.push_back ({ TemplateChoice::Kind::builtIn, name });
    // (round 190yw: the folder's .flp / .als files and its subfolders' templates too; its own .lynx files as before)
    refreshTemplates(); // (round 192b: the list as last read, read again meanwhile)
    const auto& known = templateReader().known;
    for (const auto& [path, nfo] : known.user)
        out.push_back ({ TemplateChoice::Kind::user, path });
    if (withFlStudio) // (round 190yw: FL Studio's installed templates, after the user's)
        for (const auto& [path, nfo] : known.fl)
            out.push_back ({ TemplateChoice::Kind::flStudio, path });
    return out;
}

juce::String templateChoiceName (const TemplateChoice& choice)
{
    switch (choice.kind)
    {
        case TemplateChoice::Kind::builtIn: return tr (lynx::utf8text::toJuce (choice.name));
        case TemplateChoice::Kind::user:
        case TemplateChoice::Kind::flStudio:
        {
            // (round 190yw: the .nfo's Title, FL's; else the file's name, or the folder's for a template in its own folder)
            if (const auto nfo = templateNfoOf (choice); ! nfo.title.empty())
                return lynx::utf8text::toJuce (nfo.title);
            return lynx::utf8text::toJuce (choice.name.find ('/') == std::string::npos ? templateDisplayName (choice.name) : templateItemName (choice.name));
        }
        case TemplateChoice::Kind::lynxDefault: break;
    }
    return tr ("Default");
}

std::optional<Song> makeFromTemplate (const TemplateChoice& choice)
{
    switch (choice.kind)
    {
        case TemplateChoice::Kind::builtIn:
            if (const auto i = builtInTemplateIndex (choice.name); i >= 0)
                return makeNewProject (i);
            return std::nullopt;
        case TemplateChoice::Kind::user:
        case TemplateChoice::Kind::flStudio:
        {
            // (round 190yw: also in a subfolder, an .flp / .als imported as File › Open imports it, or one of FL's)
            const auto file = templateFileOf (choice);
            if (file == juce::File() || ! file.existsAsFile())
                return std::nullopt;
            return songFromTemplateFile (file);
        }
        case TemplateChoice::Kind::lynxDefault: break;
    }
    return makeNewProject();
}

Song makeDefaultTemplateProject (bool* missing)
{
    if (missing != nullptr)
        *missing = false;
    if (auto song = makeFromTemplate (defaultTemplate()))
        return std::move (*song);
    if (missing != nullptr)
        *missing = true;
    return makeNewProject();
}

bool saveUserTemplate (const Song& song, const juce::String& name, juce::String& error)
{
    const auto legal = lynx::utf8text::toJuce (legalProjectName (name.toStdString()));
    const auto folder = userTemplatesFolder();
    if (! folder.createDirectory())
    {
        // (round 190zc-W, C-newProject 038e7a: the cause's place and the next step)
        error = tr ("The templates folder {0} could not be made. Check that its parent folder exists and is not read-only, then save the template again.",
                    { folder.getFullPathName() });
        return false;
    }
    auto copy = song;
    clearProjectClock (copy.info); // (issue #240: a template has no date or working time of its own)
    const auto saved = ProjectFile::save (copy, folder.getChildFile (legal + ProjectFile::extension), error);
    refreshTemplates(); // (round 192b: the next menu lists it)
    return saved;
}

std::string takeChosenStarterKit()
{
    return std::exchange (chosenStarterKit(), std::string());
}

OfferedPlace takeOfferedPlace()
{
    return std::exchange (offeredPlace(), OfferedPlace());
}

void showNewProjectDialog (NewProjectCallback onCreate)
{
    openToolWindow (std::make_unique<NewProjectPanel> (std::move (onCreate), true), tr ("New project"), "new-project");
}

std::unique_ptr<juce::Component> makeNewProjectPanel()
{
    return std::make_unique<NewProjectPanel> (NewProjectCallback {}, false);
}

std::unique_ptr<juce::Component> makeNewProjectPanelAsShown()
{
    return std::make_unique<NewProjectPanel> (NewProjectCallback {}, true); // (round 190qj: the remembered folder, FL's name)
}
juce::String templateChoiceDescription (const TemplateChoice& choice)
{
    if (choice.kind == TemplateChoice::Kind::lynxDefault)
        return tr (defaultDescription);
    if (choice.kind == TemplateChoice::Kind::builtIn)
    {
        const auto names = templateNames();
        for (std::size_t i = 0; i < names.size() && i < std::size (builtInDescriptions); ++i)
            if (names[i] == choice.name)
                return tr (builtInDescriptions[i]);
    }
    return {};
}
} // namespace lynx
