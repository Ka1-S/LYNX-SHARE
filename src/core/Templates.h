#pragma once

#include <string>
#include <vector>

#include "core/Song.h"

namespace lynx
{
// New project templates (File > New from template).
std::vector<std::string> templateNames();
Song makeTemplate (int index);

// The New project window (FL's "New project", interpreted; REA_rodada84): name, folder, time settings and credits.
struct NewProjectSetup
{
    std::string name;         // the project's name (file name)
    std::string folder;       // where it is saved; empty = not saved yet
    bool ownFolder = true;    // create "<folder>/<name>/" for it
    double bpm = 130.0;
    int beatsPerBar = 4;
    ProjectInfo info;
};

// A name usable as a file name: characters Windows refuses become '_', spaces/dots trimmed at the ends; empty → "Untitled".
std::string legalProjectName (const std::string& name);

// Where the project file goes: "<folder>/<name>/<name><ext>" with ownFolder, else "<folder>/<name><ext>"; empty
// when there is no folder. Uses '/' (the caller converts).
std::string newProjectPath (const NewProjectSetup& setup, const char* extension);

// Issue #251 follow-up (round 190sq, the LYNX extra "Always collect and save" on): the first save of a new project makes
// a folder for it, as Live does. `chosenFile` is what the save dialog gave ("<dir>/<typed name><ext>", '/' or '\\');
// the result is "<dir>/<name>/<name><ext>" with the name made legal (legalProjectName, as the New project window does),
// or "<dir>/<name><ext>" when <dir> already is that folder (it has the project's name). Uses '/' (the caller converts).
std::string projectFolderSavePath (const std::string& chosenFile, const char* extension);

// FL's new projects are named for you (FL 2026's Save as window for a new project, round 190qj): with no name of the
// user's (`base` empty) the first of "Project_1", "Project_2"... whose project file (and, with ownFolder, whose project
// folder) is not in `folder` yet; a name of the user's that is taken gets "_2", "_3"... (FL's Save new version). Never an
// "already exists" error. Characters a file name can't hold become '_' (legalProjectName).
std::string freeProjectName (const std::string& folder, const std::string& base, bool ownFolder, const char* extension);

// Applies the time settings (tempo 10..522, beats per bar 1..16) and the credits to a song made from a template.
void applySetup (Song& song, const NewProjectSetup& setup);

// What a new project starts with in the mixer (Options › Mixer, round 163): how many inserts, the Master's chain and
// whether the inserts have no built-in processing ("clean mixer": the per-track EQ is bypassed and hidden).
enum class MasterChain
{
    empty,      // nothing on the Master
    clipper,    // a soft clipper only (transparent below 0 dB)
    lynxDefault // LYNX's template: a limiter (transparent up to -0.3 dB)
};

struct NewProjectDefaults
{
    static constexpr int defaultInserts = 16;
    int inserts = defaultInserts;               // 0..maxMixerTracks - 1
    MasterChain master = MasterChain::lynxDefault;
    bool cleanMixer = false;
    int playlistTracks = 16;                    // tracks the Playlist shows at least (1..500)
    // FL's Options › Project settings › "Enable automatic crossfades in new projects" (round 166e; on by default)
    bool autoCrossfades = true;
    // LYNX extra (round 190gz, issue #170): "Link Playlist tracks to mixer tracks in new projects" (off: FL's tracks)
    bool linkTracks = false;
    // LYNX extra (round 190oo, design review CS O-2; on by default since round 190ro, EXTRAS-2.md ON-2: only new, empty
    // projects made in the Clip-launch layout, and their .flp / .als exports play the same as unlinked): a new project made
    // while the Clip-launch layout shows starts with Track N linked to mixer insert N (linkClipLaunchStrips), so its
    // Session mixer shows a full strip on every column, as a new Live set does
    bool clipLaunchStrips = true;

    bool operator== (const NewProjectDefaults&) const = default;

    // "key=value" lines for ui-options.txt (keys newInserts, newMasterChain, newCleanMixer, playlistTracks,
    // newAutoCrossfades, newLinkTracks, newClipLaunchStrips) and back;
    // unknown or missing keys keep the defaults, values are clamped.
    std::string toText() const;
    void readKey (const std::string& key, const std::string& value);
    // Whether `key` is one of toText's keys (the settings loader hands those to readKey). Issue #170: the loader's own
    // list missed newLinkTracks, so "Link ... in new projects" was saved but never read back at the next start.
    static bool ownsKey (const std::string& key);
};

// Applies the defaults to a song made from a built-in template (or Song::makeDefault): the mixer gets exactly
// `inserts` inserts (channels routed past them go to the Master), the Master's effects become the chosen chain and the
// clean-mixer switch is set. Effects already on inserts are kept.
void applyNewProjectDefaults (Song& song, const NewProjectDefaults& defaults);

// The app's current choice (Options › Mixer; the main window loads it from ui-options.txt).
NewProjectDefaults& newProjectDefaults();

// Round 190oo (design review CS O-2): Live's new set gives every track its own mixer strip. With the switch "Link
// Playlist tracks to mixer tracks" on (autolink), the first `tracks` Playlist tracks are linked to inserts 1..N in order:
// track N whose channel N already plays through insert N becomes that channel's instrument track (named after it), every
// other unassigned track an audio track on insert N (FL's Track mode, named as FL names it: "Insert N"); a track already
// linked, or an insert another track holds, is left alone. Nothing is routed differently, so the song sounds the same.
// Returns how many tracks were linked.
int linkClipLaunchStrips (Song& song, int tracks);
// A new project from a built-in template (-1 = LYNX's default song) with the current defaults applied.
Song makeNewProject (int templateIndex = -1);

// Round 190ad: a new project plays hosted plugins at FL's wrapper level (Song::flPluginLevels). A song that starts a
// new project takes it unless it already holds a hosted plugin channel made under LYNX's own law (a user's template
// saved before: it keeps its sound). Returns whether the song has FL's levels afterwards.
bool adoptFlPluginLevels (Song& song);

// A user template's name from its file name ("Trap kit.lynx" → "Trap kit").
std::string templateDisplayName (const std::string& fileName);

// The default template (issue #123; FL's Options › General › Miscellaneous › "Default template", REA_rodada186a): what
// LYNX opens at start-up and what File › New starts from, always as a new untitled project. Saved as one line of text:
// "" = LYNX's default song, "builtin:<name>" = a built-in template (templateNames), "user:<file name>" = a .lynx file
// in the user's templates folder. Anything unreadable reads as LYNX's default.
// Round 190yw: "user:<relative path>" also names a template in a subfolder of the templates folder ('/' between the
// folders: "Drums/Trap kit.lynx", "Minimal/Basic/Basic.flp"), and "fl:<relative path>" one of FL Studio's own templates
// in its installation's Data/Templates folder (FL 2026 keeps them as Data/Templates/<Category>/<Template>/<Name>.flp).
// A path never reaches the file system unless it stays under its folder (no "..", no absolute path, no '\' or ':').
// The forms saved before (a file name only) read exactly as they did.
struct TemplateChoice
{
    enum class Kind
    {
        lynxDefault,
        builtIn,
        user,
        flStudio // (round 190yw) FL Studio's installed templates, read-only
    };
    Kind kind = Kind::lynxDefault;
    // the built-in template's name, or the user template's file name ("Vocal chain.lynx") or relative path
    // ("Drums/Trap kit.lynx"), or the FL template's path relative to FL's Data/Templates ("Minimal/Basic/Basic.flp")
    std::string name;

    std::string toText() const;
    static TemplateChoice parse (const std::string& text);
    bool isLynxDefault() const noexcept { return kind == Kind::lynxDefault; }
    bool operator== (const TemplateChoice&) const = default;
};

// What LYNX opens at start-up without a file to open (FL's Options › General › Miscellaneous › "Startup project",
// REA_rodada186a: Empty project / Default template / Last used project; FL's default is the default template). Saved as
// "empty" / "template" / "last"; anything else reads as the default template.
enum class StartupProject
{
    emptyProject,
    defaultTemplate,
    lastProject
};
const char* startupProjectText (StartupProject choice) noexcept;
StartupProject parseStartupProject (const std::string& text) noexcept;

// The index of a built-in template by its name (templateNames), or -1.
int builtInTemplateIndex (const std::string& name);

// --- Round 190yw: templates in folders, FL / Live template files, FL's .nfo (ledger J-templates) ---------------------
// FL 2026 keeps its templates as Data/Templates/<Category>/<Template folder>/<Name>.flp with <Name>.nfo beside it, and
// File › New from template shows the categories as submenus (Advanced, Minimal, Other, Performance, Power User,
// Utility), then the templates of that level (Empty), then "Change default template..." (REA_rodada186a §1, fl-03c).

// Whether a '/'-separated path relative to a templates folder stays under it: not empty, not absolute, no segment
// empty, "." or "..", no '\', ':' or line break anywhere.
bool isSafeTemplatePath (const std::string& relativePath);

// Whether `relativePath` is a template file LYNX offers: a safe path (above) to a .lynx, .flp or .als file (any letter
// case), at most 4 folders deep, no hidden segment (a '.' first), and not one of Live's own backups (a .als in a folder
// named "Backup").
bool isTemplateFile (const std::string& relativePath);

// The name a template shows: its file name without the extension, or, for a file named like its folder (any letter
// case: FL's "Utility/Launch loop starter/Launch Loop Starter.flp"), the folder's name.
std::string templateItemName (const std::string& relativePath);

// The .nfo FL keeps beside a template: "Minimal/Basic/Basic.flp" -> "Minimal/Basic/Basic.nfo".
std::string templateNfoPath (const std::string& relativePath);

// FL's template .nfo (FLEngine reads Title, Description and MenuIconIndex, REA_rodada186a; FL 2026's own files hold
// "Description=...\r\nMenuIconIndex=-111"). Keys in any letter case, CRLF or LF, a UTF-8 or UTF-16LE byte order mark;
// text that is not UTF-8 is read as Latin-1 (Windows' ANSI). Values are trimmed; LYNX shows no pictures, the icon index
// is only kept.
struct TemplateNfo
{
    std::string title, description;
    int menuIconIndex = 0;
};
TemplateNfo parseTemplateNfo (const std::string& bytes);

// The template menus' tree (FL's File › New from template): `paths` (relative, '/'-separated, in the order to show)
// grouped by their folders. A folder that holds just one template, named like it (any letter case), is that template
// itself (no submenu of one: "Minimal/Basic/Basic.flp" is the item "Basic" in "Minimal"). Folders keep the order of
// their first template; paths that are not isTemplateFile are left out. The UI shows each level's folders (submenus)
// first, then its templates, as FL does.
struct TemplateTree
{
    std::string name;                   // the folder's name ("" for the templates folder itself)
    std::vector<TemplateTree> folders;  // its subfolders holding templates
    std::vector<std::size_t> templates; // indices into `paths`
};
TemplateTree templateTree (const std::vector<std::string>& paths);
} // namespace lynx
