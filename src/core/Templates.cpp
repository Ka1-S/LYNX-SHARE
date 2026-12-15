#include "core/Templates.h"
#include "core/Utf8Path.h"

#include "core/Effects.h"
#include "core/PlaylistOps.h"
#include "core/SynthPresets.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <system_error>

namespace lynx
{
namespace
{
SynthSettings preset (const char* name)
{
    for (const auto& [n, s] : synthPresets())
        if (n == name)
            return s;
    return {};
}

ChannelDef synth (const char* name, const char* presetName, int track, float volume = 0.78f)
{
    ChannelDef c;
    c.name = name;
    c.instrument = InstrumentKind::synth;
    c.synth = preset (presetName);
    c.mixerTrack = track;
    c.volume = volume;
    return c;
}

void steps (Pattern& p, int channel, std::initializer_list<int> list, float velocity = 0.78f)
{
    for (auto s : list)
    {
        Note n;
        n.start = (std::int64_t) s * ticksPerStep;
        n.channel = channel;
        n.velocity = velocity;
        p.notes.push_back (n);
    }
}

void notes (Pattern& p, int channel, std::initializer_list<std::array<int, 3>> list)
{
    // {step, length in steps, key}
    for (const auto& [step, length, key] : list)
    {
        Note n;
        n.start = (std::int64_t) step * ticksPerStep;
        n.length = (std::int64_t) length * ticksPerStep;
        n.key = key;
        n.channel = channel;
        p.notes.push_back (n);
    }
}

// The "Default" new project (the New project window's first entry, and a File > New that follows LYNX's default): the
// channel set with its inserts and the Master limiter, and EMPTY steps (round 170h2: the four-on-the-floor is the "Basic
// beat" template). The "Empty" template is FL's: one Sampler channel on the Master, added below.
Song defaultChannelsProject()
{
    auto s = Song::makeDefault();
    s.patterns[0].notes.clear();
    return s;
}
} // namespace

std::vector<std::string> templateNames()
{
    return { "Empty", "Basic beat", "Trap with 808", "House" };
}

Song makeTemplate (int index)
{
    if (index == 1)
        return Song::makeDefault();

    if (index == 0)
    {
        // FL's Empty template (Data/Templates/Empty/Empty.flp, checked in FL 2026 in round 190qj): one Sampler channel with
        // no sample (a sample dropped on it fills it) on the Master ("---", no insert), an empty pattern, empty inserts,
        // nothing on the Master (no limiter: that is the "Basic with limiter" template's), 140 BPM
        auto s = Song::makeDefault();
        s.channels.clear();
        ChannelDef sampler;
        sampler.name = "Sampler";
        sampler.instrument = InstrumentKind::sampler;
        sampler.mixerTrack = 0;
        s.channels.push_back (sampler);
        s.patterns[0].notes.clear();
        s.mixer[0].effects.clear();
        s.bpm = 140.0;
        return s;
    }

    auto s = Song::makeDefault();
    s.patterns[0].notes.clear();
    auto& p = s.patterns[0];

    if (index == 2) // trap: 140 BPM, fast hats, 808 with slide
    {
        s.bpm = 140.0;
        p.name = "Trap";
        p.lengthTicks = (std::int64_t) ppq * 4 * 2;
        steps (p, 0, { 0, 10, 16, 26 }, 0.9f);
        steps (p, 3, { 8, 24 });
        for (int i = 0; i < 32; i += 2)
            steps (p, 2, { i }, i % 4 == 0 ? 0.7f : 0.45f);
        steps (p, 2, { 13, 29 }, 0.5f);
        s.channels[4] = synth ("808", "808 Bass", 5, 0.85f);
        notes (p, 4, { { { 0, 6, 36 } }, { { 10, 4, 36 } }, { { 16, 6, 39 } }, { { 26, 6, 34 } } });
        Note glide;
        glide.start = 28 * ticksPerStep;
        glide.length = 2 * ticksPerStep;
        glide.key = 41;
        glide.channel = 4;
        glide.slide = true;
        p.notes.push_back (glide);
        s.swing = 0.0f;
    }
    else // house: 124 BPM, four on the floor, clap, off-beat hats, bass and chord
    {
        s.bpm = 124.0;
        p.name = "House";
        steps (p, 0, { 0, 4, 8, 12 }, 0.9f);
        steps (p, 1, { 4, 12 });
        steps (p, 2, { 2, 6, 10, 14 }, 0.6f);
        s.channels[4] = synth ("Bass", "Reese Bass", 5);
        notes (p, 4, { { { 2, 2, 33 } }, { { 6, 2, 33 } }, { { 10, 2, 36 } }, { { 14, 2, 31 } } });
        s.channels.push_back (synth ("Chord", "Pluck", 6, 0.6f));
        for (int key : { 57, 60, 64 })
            notes (p, 5, { { { 3, 1, key } }, { { 7, 1, key } }, { { 11, 1, key } } });
        s.swing = 0.15f;
    }

    p.sortNotes();
    return s;
}

std::string legalProjectName (const std::string& name)
{
    std::string out;
    for (auto c : name)
        out += std::string ("<>:\"/\\|?*").find (c) != std::string::npos || (unsigned char) c < 32 ? '_' : c;
    const auto first = out.find_first_not_of (" .");
    if (first == std::string::npos)
        return "Untitled";
    out.erase (0, first);
    while (! out.empty() && (out.back() == ' ' || out.back() == '.'))
        out.pop_back();
    if (out.empty())
        return "Untitled";
    // round 190ue (PR #373): the names Windows keeps for its devices ("CON", "nul.backup", "COM1"...) can't be a file or a
    // folder there, also with an extension; they get a '_' so a project saved on Linux or macOS opens on Windows too
    auto stem = out.substr (0, out.find ('.'));
    for (auto& c : stem)
        c = (char) std::toupper ((unsigned char) c);
    const auto numbered = stem.size() == 4 && (stem.compare (0, 3, "COM") == 0 || stem.compare (0, 3, "LPT") == 0) && stem[3] >= '1' && stem[3] <= '9';
    if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL" || numbered)
        out.insert (stem.size(), "_");
    return out;
}

std::string newProjectPath (const NewProjectSetup& setup, const char* extension)
{
    if (setup.folder.empty())
        return {};
    auto folder = setup.folder;
    while (folder.size() > 1 && (folder.back() == '/' || folder.back() == '\\'))
        folder.pop_back();
    const auto name = legalProjectName (setup.name);
    return folder + "/" + (setup.ownFolder ? name + "/" : std::string()) + name + extension;
}

std::string projectFolderSavePath (const std::string& chosenFile, const char* extension)
{
    const auto slash = chosenFile.find_last_of ("/\\");
    auto dir = slash == std::string::npos ? std::string() : slash == 0 ? std::string ("/") : chosenFile.substr (0, slash);
    auto name = slash == std::string::npos ? chosenFile : chosenFile.substr (slash + 1);
    const std::string ext (extension);
    const auto lower = [] (std::string t) {
        for (auto& c : t)
            c = (char) std::tolower ((unsigned char) c);
        return t;
    };
    if (name.size() > ext.size() && lower (name.substr (name.size() - ext.size())) == lower (ext))
        name.erase (name.size() - ext.size());
    name = legalProjectName (name);
    for (auto& c : dir)
        if (c == '\\')
            c = '/';
    while (dir.size() > 1 && dir.back() == '/')
        dir.pop_back();
    const auto last = dir.find_last_of ('/');
    const auto dirName = last == std::string::npos ? dir : dir.substr (last + 1);
    const auto prefix = dir.empty() ? std::string() : dir == "/" ? dir : dir + "/";
    return prefix + (dirName == name ? std::string() : name + "/") + name + ext;
}

std::string freeProjectName (const std::string& folder, const std::string& base, bool ownFolder, const char* extension)
{
    // FL 2026's "Save as" window for a new project (TNewProjForm, seen in round 190qj): the name is filled in as
    // "Project_1", "Project_2"... (the first whose project folder is not there yet); a name of the user's that is taken
    // gets FL's "_2", "_3"... (as File › Save new version: "Song" -> "Song_2")
    const auto series = base.find_first_not_of (" \t") == std::string::npos;
    const auto stem = series ? std::string ("Project") : legalProjectName (base);
    const auto candidate = [&] (int n) { return n == 0 ? stem : stem + "_" + std::to_string (series ? n : n + 1); };
    NewProjectSetup setup;
    setup.folder = folder;
    setup.ownFolder = ownFolder;
    std::error_code ec;
    for (int n = series ? 1 : 0; n < 10000; ++n)
    {
        setup.name = candidate (n);
        const auto path = newProjectPath (setup, extension);
        if (path.empty())
            return setup.name; // (not saved yet: no folder to clash with)
        const auto file = upath::fromUtf8 (path);
        if (std::filesystem::exists (file, ec))
            continue;
        if (ownFolder && std::filesystem::exists (file.parent_path(), ec)) // (an empty or older folder there too)
            continue;
        return setup.name;
    }
    return candidate (series ? 1 : 0);
}

void applySetup (Song& song, const NewProjectSetup& setup)
{
    song.bpm = std::clamp (setup.bpm, 10.0, 522.0);
    song.beatsPerBar = std::clamp (setup.beatsPerBar, 1, 16);
    song.info = setup.info;
    if (song.info.title.empty() && ! setup.name.empty())
        song.info.title = setup.name;
}

std::string TemplateChoice::toText() const
{
    if (name.empty())
        return {};
    switch (kind)
    {
        case Kind::builtIn: return "builtin:" + name;
        case Kind::user: return "user:" + name;
        case Kind::flStudio: return "fl:" + name; // (round 190yw)
        case Kind::lynxDefault: break;
    }
    return {};
}

TemplateChoice TemplateChoice::parse (const std::string& text)
{
    auto take = [&text] (const char* prefix, Kind kind) -> std::optional<TemplateChoice> {
        const std::string p (prefix);
        if (text.size() <= p.size() || text.compare (0, p.size(), p) != 0)
            return std::nullopt;
        TemplateChoice c;
        c.kind = kind;
        c.name = text.substr (p.size());
        // round 190yw: a template in a subfolder ('/' between the folders), only as a path that stays under its folder
        if (c.name.find ('/') != std::string::npos)
        {
            if (! isSafeTemplatePath (c.name))
                return std::nullopt;
            return c;
        }
        // (a file name only: a path or a line break in the settings file never reaches the file system)
        if (c.name.find_first_of ("/\\\r\n") != std::string::npos || c.name == "." || c.name == "..")
            return std::nullopt;
        return c;
    };
    if (auto c = take ("builtin:", Kind::builtIn); c && builtInTemplateIndex (c->name) >= 0)
        return *c;
    if (auto c = take ("user:", Kind::user))
        return *c;
    if (auto c = take ("fl:", Kind::flStudio)) // (round 190yw: FL Studio's installed templates)
        return *c;
    return {};
}

const char* startupProjectText (StartupProject choice) noexcept
{
    switch (choice)
    {
        case StartupProject::emptyProject: return "empty";
        case StartupProject::lastProject: return "last";
        case StartupProject::defaultTemplate: break;
    }
    return "template";
}

StartupProject parseStartupProject (const std::string& text) noexcept
{
    if (text == "empty")
        return StartupProject::emptyProject;
    if (text == "last")
        return StartupProject::lastProject;
    return StartupProject::defaultTemplate;
}

int builtInTemplateIndex (const std::string& name)
{
    const auto names = templateNames();
    for (int i = 0; i < (int) names.size(); ++i)
        if (names[(std::size_t) i] == name)
            return i;
    return -1;
}

std::string templateDisplayName (const std::string& fileName)
{
    auto name = fileName;
    const auto slash = name.find_last_of ("/\\");
    if (slash != std::string::npos)
        name.erase (0, slash + 1);
    const auto dot = name.find_last_of ('.');
    if (dot != std::string::npos && dot > 0)
        name.erase (dot);
    return name;
}

// --- Round 190yw: templates in folders, FL / Live template files, FL's .nfo ---------------------------------------------
namespace
{
std::vector<std::string> templatePathParts (const std::string& path)
{
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (;;)
    {
        const auto slash = path.find ('/', start);
        parts.push_back (path.substr (start, slash == std::string::npos ? std::string::npos : slash - start));
        if (slash == std::string::npos)
            return parts;
        start = slash + 1;
    }
}

std::string lowerAscii (std::string text)
{
    for (auto& c : text)
        c = (char) std::tolower ((unsigned char) c);
    return text;
}

// a file name without its extension (".hidden" stays as it is, as templateDisplayName does)
std::string templateStem (const std::string& fileName)
{
    const auto dot = fileName.find_last_of ('.');
    return dot == std::string::npos || dot == 0 ? fileName : fileName.substr (0, dot);
}

void appendUtf8 (std::string& out, std::uint32_t cp)
{
    if (cp < 0x80)
        out += (char) cp;
    else if (cp < 0x800)
    {
        out += (char) (0xC0 | (cp >> 6));
        out += (char) (0x80 | (cp & 0x3F));
    }
    else if (cp < 0x10000)
    {
        out += (char) (0xE0 | (cp >> 12));
        out += (char) (0x80 | ((cp >> 6) & 0x3F));
        out += (char) (0x80 | (cp & 0x3F));
    }
    else
    {
        out += (char) (0xF0 | (cp >> 18));
        out += (char) (0x80 | ((cp >> 12) & 0x3F));
        out += (char) (0x80 | ((cp >> 6) & 0x3F));
        out += (char) (0x80 | (cp & 0x3F));
    }
}

bool isUtf8 (const std::string& text)
{
    for (std::size_t i = 0; i < text.size();)
    {
        const auto c = (unsigned char) text[i];
        const int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (more < 0 || i + (std::size_t) more >= text.size() + (more == 0 ? 1 : 0))
            return false;
        for (int k = 1; k <= more; ++k)
            if (((unsigned char) text[i + (std::size_t) k] & 0xC0) != 0x80)
                return false;
        i += (std::size_t) more + 1;
    }
    return true;
}

std::string trimmedText (const std::string& text)
{
    const auto first = text.find_first_not_of (" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = text.find_last_not_of (" \t\r\n");
    return text.substr (first, last - first + 1);
}
} // namespace

bool isSafeTemplatePath (const std::string& relativePath)
{
    if (relativePath.empty() || relativePath.front() == '/' || relativePath.find_first_of (std::string ("\\:\r\n\0", 5)) != std::string::npos)
        return false;
    for (const auto& part : templatePathParts (relativePath))
        if (part.empty() || part == "." || part == "..")
            return false;
    return true;
}

bool isTemplateFile (const std::string& relativePath)
{
    if (! isSafeTemplatePath (relativePath))
        return false;
    const auto parts = templatePathParts (relativePath);
    if (parts.size() > 5) // (at most 4 folders deep: FL's own go 2 deep, "Advanced/Electronic/Trap.flp")
        return false;
    for (const auto& part : parts)
        if (part.front() == '.')
            return false;
    const auto& file = parts.back();
    const auto dot = file.find_last_of ('.');
    if (dot == std::string::npos)
        return false;
    const auto extension = lowerAscii (file.substr (dot));
    if (extension != ".lynx" && extension != ".flp" && extension != ".als") // (".lynx" = ProjectFile::extension)
        return false;
    // (Live keeps the older versions of a set in "Backup/<name> [date].als" beside it: not templates)
    return ! (extension == ".als" && parts.size() >= 2 && lowerAscii (parts[parts.size() - 2]) == "backup");
}

std::string templateItemName (const std::string& relativePath)
{
    const auto parts = templatePathParts (relativePath);
    const auto stem = templateStem (parts.back());
    if (parts.size() >= 2 && lowerAscii (stem) == lowerAscii (parts[parts.size() - 2]))
        return parts[parts.size() - 2]; // (FL's "Launch loop starter/Launch Loop Starter.flp": the folder names it)
    return stem;
}

std::string templateNfoPath (const std::string& relativePath)
{
    const auto slash = relativePath.find_last_of ('/');
    const auto fileStart = slash == std::string::npos ? 0 : slash + 1;
    const auto dot = relativePath.find_last_of ('.');
    if (dot == std::string::npos || dot <= fileStart)
        return relativePath + ".nfo";
    return relativePath.substr (0, dot) + ".nfo";
}

TemplateNfo parseTemplateNfo (const std::string& bytes)
{
    std::string text;
    const auto byte = [&bytes] (std::size_t i) { return (std::uint32_t) (unsigned char) bytes[i]; };
    if (bytes.size() >= 2 && byte (0) == 0xFF && byte (1) == 0xFE) // UTF-16LE (Windows' "Unicode" text)
    {
        for (std::size_t i = 2; i + 1 < bytes.size(); i += 2)
        {
            auto cp = byte (i) | (byte (i + 1) << 8);
            if (cp >= 0xD800 && cp < 0xDC00 && i + 3 < bytes.size())
            {
                const auto low = byte (i + 2) | (byte (i + 3) << 8);
                if (low >= 0xDC00 && low < 0xE000)
                {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    i += 2;
                }
            }
            if (cp >= 0xD800 && cp < 0xE000)
                cp = 0xFFFD;
            appendUtf8 (text, cp);
        }
    }
    else
    {
        text = bytes.size() >= 3 && byte (0) == 0xEF && byte (1) == 0xBB && byte (2) == 0xBF ? bytes.substr (3) : bytes;
        if (! isUtf8 (text)) // (FL writes ANSI: read as Latin-1)
        {
            std::string utf8;
            for (const auto c : text)
                appendUtf8 (utf8, (unsigned char) c);
            text = std::move (utf8);
        }
    }

    TemplateNfo nfo;
    std::size_t start = 0;
    while (start <= text.size())
    {
        auto end = text.find ('\n', start);
        if (end == std::string::npos)
            end = text.size();
        const auto line = text.substr (start, end - start);
        start = end + 1;
        const auto equals = line.find ('=');
        if (equals == std::string::npos)
            continue;
        const auto key = lowerAscii (trimmedText (line.substr (0, equals)));
        const auto value = trimmedText (line.substr (equals + 1));
        if (key == "title")
            nfo.title = value;
        else if (key == "description")
            nfo.description = value;
        else if (key == "menuiconindex")
        {
            try
            {
                nfo.menuIconIndex = std::stoi (value);
            }
            catch (...)
            {
            }
        }
    }
    return nfo;
}

TemplateTree templateTree (const std::vector<std::string>& paths)
{
    // how many templates each folder holds itself (a folder with one, named like it, is that template: FL's layout)
    std::map<std::string, int> perFolder;
    const auto folderOf = [] (const std::string& path) {
        const auto slash = path.find_last_of ('/');
        return slash == std::string::npos ? std::string() : path.substr (0, slash);
    };
    for (const auto& path : paths)
        if (isTemplateFile (path))
            ++perFolder[folderOf (path)];

    TemplateTree root;
    for (std::size_t i = 0; i < paths.size(); ++i)
    {
        const auto& path = paths[i];
        if (! isTemplateFile (path))
            continue;
        auto folders = templatePathParts (path);
        const auto file = folders.back();
        folders.pop_back();
        if (! folders.empty() && perFolder[folderOf (path)] == 1 && lowerAscii (templateStem (file)) == lowerAscii (folders.back()))
            folders.pop_back();
        auto* node = &root;
        for (const auto& folder : folders)
        {
            const auto it = std::find_if (node->folders.begin(), node->folders.end(), [&folder] (const TemplateTree& t) { return t.name == folder; });
            if (it != node->folders.end())
                node = &*it;
            else
            {
                TemplateTree sub;
                sub.name = folder;
                node->folders.push_back (std::move (sub));
                node = &node->folders.back();
            }
        }
        node->templates.push_back (i);
    }
    return root;
}

std::string NewProjectDefaults::toText() const
{
    const char* chain = master == MasterChain::empty ? "empty" : master == MasterChain::clipper ? "clipper" : "default";
    return "newInserts=" + std::to_string (inserts) + "\nnewMasterChain=" + chain + "\nnewCleanMixer=" + (cleanMixer ? "1" : "0")
           + "\nplaylistTracks=" + std::to_string (playlistTracks) + "\nnewAutoCrossfades=" + (autoCrossfades ? "1" : "0")
           + "\nnewLinkTracks=" + (linkTracks ? "1" : "0") + "\nnewClipLaunchStrips=" + (clipLaunchStrips ? "1" : "0") + "\n";
}

bool NewProjectDefaults::ownsKey (const std::string& key)
{
    return key == "newInserts" || key == "newMasterChain" || key == "newCleanMixer" || key == "playlistTracks" || key == "newAutoCrossfades"
           || key == "newLinkTracks" || key == "newClipLaunchStrips";
}

void NewProjectDefaults::readKey (const std::string& key, const std::string& value)
{
    auto number = [&value] (int fallback) {
        try
        {
            return std::stoi (value);
        }
        catch (...)
        {
            return fallback;
        }
    };

    if (key == "newInserts")
        inserts = std::clamp (number (defaultInserts), 0, maxMixerTracks - 1);
    else if (key == "newMasterChain")
        master = value == "empty" ? MasterChain::empty : value == "clipper" ? MasterChain::clipper : MasterChain::lynxDefault;
    else if (key == "newCleanMixer")
        cleanMixer = value == "1";
    else if (key == "playlistTracks")
        playlistTracks = std::clamp (number (16), 1, 500);
    else if (key == "newAutoCrossfades")
        autoCrossfades = value != "0";
    else if (key == "newLinkTracks")
        linkTracks = value == "1";
    else if (key == "newClipLaunchStrips") // (round 190oo CS O-2)
        clipLaunchStrips = value == "1";
}

void applyNewProjectDefaults (Song& song, const NewProjectDefaults& defaults)
{
    const auto inserts = std::clamp (defaults.inserts, 0, maxMixerTracks - 1);
    if (song.mixer.empty())
        song.mixer = Song::defaultMixer (inserts);
    else if ((int) song.mixer.size() > inserts + 1)
        song.mixer.resize ((std::size_t) inserts + 1);
    else
        while ((int) song.mixer.size() < inserts + 1)
        {
            MixerTrack track;
            track.name = "Insert " + std::to_string (song.mixer.size());
            song.mixer.push_back (std::move (track));
        }

    // nothing may point past the last insert
    for (auto& c : song.channels)
        if (c.mixerTrack > inserts)
            c.mixerTrack = 0;
    for (auto& m : song.mixer)
        m.sends.erase (std::remove_if (m.sends.begin(), m.sends.end(), [inserts] (const MixerSend& s) { return s.target > inserts; }), m.sends.end());
    for (auto& p : song.playlistTracks)
        if (p.mixerTrack > inserts)
            p.mixerTrack = -1;

    auto& master = song.mixer[0].effects;
    switch (defaults.master)
    {
        case MasterChain::empty: master.clear(); break;
        case MasterChain::clipper:
            master.clear();
            master.push_back (makeEffectSlot (EffectKind::fruitySoftClipper));
            break;
        case MasterChain::lynxDefault: break; // the template's own chain
    }

    song.cleanMixer = defaults.cleanMixer;
    song.autoCrossfades = defaults.autoCrossfades;
    song.linkTracksToMixer = defaults.linkTracks; // (round 190gz: a template's tracks with clips are linked too)
    if (defaults.linkTracks)
        autolink::setOn (song, true);
    song.playTruncatedNotes = true; // (on in FL's Empty template and new projects)
    song.muteRunsEffects = true;    // (FL's muted insert, round 190y)
    song.patternClipTakeover = true; // (FL's pattern clip takeover, issue #158)
    song.slideNoteProps = true;      // (FL's slide notes move velocity, pan and Mod X / Y too, issue #236)
    song.exportMarkers = true;       // (FL's export follows the Start and skip markers, round 190pr)
}

int linkClipLaunchStrips (Song& song, int tracks)
{
    autolink::setOn (song, true);
    int linked = 0;
    const auto last = std::min (tracks, (int) song.mixer.size() - 1);
    for (int t = 0; t < last; ++t)
    {
        const auto mixer = t + 1;
        if (t < (int) song.playlistTracks.size() && song.playlistTracks[(std::size_t) t].mode != PlaylistTrackMode::unassigned)
            continue;
        if (t < (int) song.channels.size() && song.channels[(std::size_t) t].mixerTrack == mixer
            && trackmodes::makeInstrumentTrack (song, t, t))
        {
            ++linked;
            continue;
        }
        if (trackmodes::canLinkToMixerTrack (song, t, mixer) && trackmodes::linkToMixerTrack (song, t, mixer))
            ++linked;
    }
    return linked;
}

NewProjectDefaults& newProjectDefaults()
{
    static NewProjectDefaults defaults;
    return defaults;
}

Song makeNewProject (int templateIndex)
{
    // round 170h2 (user decision): the default new project is FL's way — the channels, their inserts and the Master
    // limiter, with EMPTY steps (the four-on-the-floor stays in the "Basic beat" template). The built-in "Empty" template
    // (index 0) is a single Sampler instead, as FL's.
    auto song = templateIndex < 0 ? defaultChannelsProject() : makeTemplate (templateIndex);
    applyNewProjectDefaults (song, newProjectDefaults());
    adoptFlPluginLevels (song); // (the built-in templates hold no hosted plugin: every new project gets FL's levels)
    return song;
}

bool adoptFlPluginLevels (Song& song)
{
    if (! song.flPluginLevels
        && std::none_of (song.channels.begin(), song.channels.end(), [] (const ChannelDef& c) {
               // (also a plugin not found on this PC: the channel becomes a hosted plugin again when it is installed)
               return c.instrument == InstrumentKind::plugin || c.plugin.foreign.format != ForeignPlugin::Format::none;
           }))
        song.flPluginLevels = true;
    return song.flPluginLevels;
}
} // namespace lynx
