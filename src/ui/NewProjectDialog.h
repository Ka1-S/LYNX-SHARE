#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/Song.h"
#include "core/Templates.h"

namespace lynx
{
// The New project window (FL's "New project", interpreted; REA_rodada84): a template (LYNX's default, the built-in
// ones, or the user's own .lynx files in Documents\LYNX\Templates), name and folder, tempo and time signature, the
// project's credits. `onCreate` receives the new song and, when a folder was chosen, the file it should be saved to.
using NewProjectCallback = std::function<void (Song song, juce::File file)>;
void showNewProjectDialog (NewProjectCallback onCreate);
// Round 190zp-B (audit C-newProject 20e675, ledger bandlab:templates-004): BandLab's Sampler starter kits as templates, in the
// Simple layout's New project window: the kits offered (genre id, label: FL Studio's Loop Starter genres while FL's packs
// are installed, ui/SimpleDock.h starterKitList; set by the main window, none without FL) and the kit the last Create
// picked ("" = none; taking it clears it). The main window then adds a Sampler track with the kit on its 16 pads.
inline std::function<std::vector<std::pair<std::string, juce::String>>()> starterKitTemplates;
std::string takeChosenStarterKit();
// Round 192b (Discussion #601): the folder the user chose in the window when the last Create left the project unsaved ("Save it there now" off): the
// first File › Save offers it, with the name typed in the window. An invalid folder: none chosen; taking it clears it. (A whole path typed as the name is
// both, ui/TypedPath.h.)
struct OfferedPlace
{
    juce::File folder;
    juce::String name;
};
OfferedPlace takeOfferedPlace();
// ... and whether that save puts the project in a folder of its own there (the Save as window does, unless the user takes its tick off; so does "Always
// collect and save"): the line under the folder says which. Set by the main window; unset: no.
inline std::function<bool()> firstSaveMakesFolder;

// Whether File › New opens the window (the "Don't show this again" choice), and the user templates' folder.
bool newProjectDialogEnabled();
juce::File userTemplatesFolder();
// Issue #406 (round 190vm): the templates' folder is Documents/LYNX/Templates (user content beside the projects, as FL Studio
// keeps its templates with the user's data), unless Settings › Files › "Templates folder" chose another one (kept in
// templates-folder.txt in the settings folder; empty or missing: the default).
juce::File defaultTemplatesFolder();
juce::String chosenTemplatesFolder();               // the saved choice ("" = the default)
void setTemplatesFolder (const juce::String& path); // "" = back to the default
// A user template's file (issue #346: the "could not be opened" box names it); an invalid file for the built-in ones.
// Round 190yw: also a template in a subfolder, and one of FL Studio's (flStudioTemplatesFolder).
juce::File templateFileOf (const TemplateChoice& choice);
// Round 190yw (J-templates:2.0:aebbb0): FL Studio's own templates folder (<FL>/Data/Templates, 35 templates in FL 2026)
// when FL is installed on this computer (the installation LYNX already uses: flStudioAccess); an invalid file otherwise.
// LYNX only reads them, as File › Open reads an .flp: nothing of FL's ships with LYNX.
juce::File flStudioTemplatesFolder();
// Round 190yw (J-templates:6.0:0b5853): how a template that is an FL project or a Live set (.flp / .als) becomes a song:
// the import File › Open uses for that format (the main window sets it to AudioEngine::readOtherProject). Unset: such
// a template can't be made (makeFromTemplate gives nullopt).
using TemplateImporter = std::function<std::optional<Song> (const juce::File& file, juce::String& error)>;
void setTemplateImporter (TemplateImporter importer);

// The default template (issue #123; FL's Options › General › "Default template"): what LYNX opens at start-up and what
// File › New starts from, always as a new untitled project. Kept in new-project.txt ("defaultTemplate=").
TemplateChoice defaultTemplate();
void setDefaultTemplate (const TemplateChoice& choice);
// FL's "Startup project" (Settings › General › Startup): an empty project, the default template or the last project.
StartupProject startupProject();
void setStartupProject (StartupProject choice);
// Every template that can be the default: LYNX's default song, the built-in ones, then the user's (by name).
// Round 190yw: the user's are the .lynx, .flp and .als files of the templates folder and its subfolders (core/Templates.h
// isTemplateFile; by their path, the folder's own files as before); `withFlStudio` adds FL Studio's installed templates
// after them (TemplateChoice::Kind::flStudio), as the File menu and Settings' Default template show them.
std::vector<TemplateChoice> availableTemplates (bool withFlStudio = false);
// Round 192b: the list as last read (kept between starts): nothing here waits for the disk. Each call has the folders read
// again on a thread of their own; templatesChanged() tells when that brought another list. startTemplates: once, by the
// main window (`keep`: the list is remembered in the settings). waitForTemplates: tests, tools.
void startTemplates (bool keep);
void refreshTemplates();
juce::ChangeBroadcaster& templatesChanged();
int templatesVersion(); // (how many times it changed)
void waitForTemplates();
// Round 190yw: the templates of one kind (user or flStudio) in `choices` added to `menu` as FL's File › New from template
// shows them: each folder a submenu (folders first), then the templates of that level (core/Templates.h templateTree).
// `addItem` adds the item for choices[index] to the menu it is given.
void addTemplateTree (juce::PopupMenu& menu, const std::vector<TemplateChoice>& choices, TemplateChoice::Kind kind,
                      const std::function<void (juce::PopupMenu&, std::size_t index)>& addItem);
// Round 190yw (J-templates:2.0:81c5ca): the .nfo FL keeps beside a template (Title, Description), empty when there is none.
TemplateNfo templateNfoOf (const TemplateChoice& choice);
// The name shown for a choice (a built-in one translated, a user one without its extension; round 190yw: the .nfo's Title
// when it has one, and a template in a folder of its own named after the folder, core/Templates.h templateItemName).
juce::String templateChoiceName (const TemplateChoice& choice);
// Round 190yl (audit C-startPage 3f016d): the line under a template's name, as the New project window shows it (LYNX's
// default and the built-in ones; "" for a user's file).
juce::String templateChoiceDescription (const TemplateChoice& choice);
// A new song from a template (LYNX's own follow Options › Mixer; a user's stays as saved); nullopt when a user
// template's file is gone or unreadable.
std::optional<Song> makeFromTemplate (const TemplateChoice& choice);
// A new song from the default template; LYNX's default song when that template is gone (`missing` then true).
Song makeDefaultTemplateProject (bool* missing = nullptr);

// Saves `song` as a user template named `name` (File › Save as template...). False with `error` on failure.
bool saveUserTemplate (const Song& song, const juce::String& name, juce::String& error);

// The window's content, for --snapshot mode (sample user templates, nothing saved).
std::unique_ptr<juce::Component> makeNewProjectPanel();
// The window as File › New shows it (the profile's remembered folder; the name filled in as FL does, round 190qj).
std::unique_ptr<juce::Component> makeNewProjectPanelAsShown();
} // namespace lynx
