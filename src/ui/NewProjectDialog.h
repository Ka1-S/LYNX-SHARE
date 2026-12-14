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
juce::File templateFileOf (const TemplateChoice& choice);

// The default template (issue #123; FL's Options › General › "Default template"): what LYNX opens at start-up and what
// File › New starts from, always as a new untitled project. Kept in new-project.txt ("defaultTemplate=").
TemplateChoice defaultTemplate();
void setDefaultTemplate (const TemplateChoice& choice);
// FL's "Startup project" (Settings › General › Startup): an empty project, the default template or the last project.
StartupProject startupProject();
void setStartupProject (StartupProject choice);
// Every template that can be the default: LYNX's default song, the built-in ones, then the user's (by name).
std::vector<TemplateChoice> availableTemplates();
// The name shown for a choice (a built-in one translated, a user one without its extension).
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
