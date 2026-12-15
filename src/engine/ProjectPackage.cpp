#include "platform/Paths.h"
#include "engine/SafeText.h"
#include "core/SafeLimits.h"
#include "ui/I18n.h"
#include "engine/SafeWrite.h"
#include "engine/ProjectPackage.h"

#include "core/MissingFiles.h"
#include "core/NativeEngines.h"
#include "core/ProjectSafety.h"
#include "engine/ProjectFile.h"

namespace lynx::ProjectPackage
{
namespace
{
juce::String str (const std::string& s) { return lynx::utf8text::toJuce (s); }

juce::File fileFor (const std::string& path)
{
    const auto p = str (path);
    return juce::File::isAbsolutePath (p) ? juce::File (p) : juce::File();
}
} // namespace

juce::StringArray flDataUsed (const Song& song)
{
    // FL's own data the channels' engines read (core/NativeEngines.h dataSource: FL's, or FL's path kept where LYNX's own
    // set or nothing plays in its place); FL Studio Mobile builds and LYNX's own sets are not FL's installed files
    juce::StringArray lines;
    for (std::size_t i = 0; i < song.channels.size(); ++i)
    {
        const auto& c = song.channels[i];
        const auto source = natives::dataSource (c);
        if (source != natives::DataSource::fl && source != natives::DataSource::ownForFl && source != natives::DataSource::missing)
            continue;
        const auto name = c.name.empty() ? "Channel " + std::to_string (i + 1) : c.name;
        lines.addIfNotAlreadyThere (str (name) + ": " + str (c.samplePath));
    }
    return lines;
}

bool exportZip (const Song& song, const juce::String& projectName, const juce::File& zip, Result& result, juce::String& error)
{
    result = {};
    result.flData = flDataUsed (song);
    // FL's zipped loop package (round 190oq, REA FUN_011dc560): the project and its files side by side, flat, by name
    // (FL warns when two have one name and may lose one; LYNX gives the second a unique name instead)
    const auto plan = safety::packagePlan (song, "");

    Song packed = song;
    std::map<std::string, std::string> relink;
    juce::ZipFile::Builder builder;

    for (const auto& [original, inside] : plan)
    {
        const auto source = fileFor (original);
        if (! source.existsAsFile())
        {
            result.missing.add (str (original));
            continue; // the project keeps the old path (the Missing files dialog can find it later)
        }
        builder.addFile (source, 0, str (inside)); // samples are already compressed audio or barely compress
        relink[original] = inside;
        ++result.files;
    }
    applyRelocations (packed, relink);

    const auto name = juce::File::createLegalFileName (projectName.isNotEmpty() ? projectName : juce::String ("untitled"));
    const auto json = ProjectFile::toJson (packed);
    builder.addEntry (new juce::MemoryInputStream (json.toRawUTF8(), json.getNumBytesAsUTF8(), true), 9, name + ProjectFile::extension,
                      juce::Time::getCurrentTime());

    // (round 190rm: engine/SafeWrite.h: checked before the swap; a full disk left a cut .zip that "saved" before)
    juce::String why;
    if (! safewrite::writeWith (zip, [&builder] (juce::OutputStream& out) { return builder.writeToStream (out, nullptr); }, why))
    {
        error = tr ("Not written: {0}. {1} was not changed.", { tr (why), zip.getFileName() });
        return false;
    }
    return true;
}

bool collectSamples (const Song& song, const juce::File& folder, std::map<std::string, std::string>& relink, Result& result,
                     juce::String& error)
{
    result = {};
    result.flData = flDataUsed (song);
    relink.clear();
    if (! folder.createDirectory())
    {
        error = "could not create " + folder.getFullPathName();
        return false;
    }

    for (const auto& original : safety::referencedSamples (song))
    {
        const auto source = fileFor (original);
        if (! source.existsAsFile())
        {
            result.missing.add (str (original));
            continue;
        }
        if (source.getParentDirectory() == folder) // already there
        {
            relink[original] = source.getFullPathName().toStdString();
            continue;
        }
        const auto stem = safety::uniqueName (source.getFileNameWithoutExtension().toStdString(), [&] (const std::string& s) {
            return folder.getChildFile (str (s) + source.getFileExtension()).exists();
        });
        const auto target = folder.getChildFile (str (stem) + source.getFileExtension());
        if (! source.copyFileTo (target))
        {
            error = "could not copy " + source.getFullPathName();
            return false;
        }
        relink[original] = target.getFullPathName().toStdString();
        ++result.files;
    }
    return true;
}

bool copyDataFiles (const Song& song, const juce::File& folder, Result& result, juce::String& error)
{
    // FL's Export › Project data files (round 190oq, REA FUN_011ec0f0): every file the project uses copied flat into one
    // folder (unique names, nothing overwritten); the project keeps its own paths and no project file is written
    result = {};
    result.flData = flDataUsed (song);
    if (! folder.createDirectory())
    {
        error = "could not create " + folder.getFullPathName();
        return false;
    }
    for (const auto& original : safety::referencedSamples (song))
    {
        const auto source = fileFor (original);
        if (! source.existsAsFile())
        {
            result.missing.add (str (original));
            continue;
        }
        const auto stem = safety::uniqueName (source.getFileNameWithoutExtension().toStdString(), [&] (const std::string& n) {
            return folder.getChildFile (str (n) + source.getFileExtension()).exists();
        });
        if (! source.copyFileTo (folder.getChildFile (str (stem) + source.getFileExtension())))
        {
            error = "could not copy " + source.getFullPathName();
            return false;
        }
        ++result.files;
    }
    return true;
}

bool collectIntoProject (const Song& song, const juce::File& projectFolder, std::map<std::string, std::string>& relink, Result& result,
                         juce::String& error)
{
    // Live's File › Collect All and Save (round 190oq, issue #251): the files outside the project's folder are copied into
    // <project>/Samples/Imported and the project uses the copies; files already inside the folder stay where they are
    result = {};
    result.flData = flDataUsed (song);
    relink.clear();
    const auto target = projectFolder.getChildFile ("Samples").getChildFile ("Imported");
    for (const auto& original : safety::referencedSamples (song))
    {
        const auto source = fileFor (original);
        if (! source.existsAsFile())
        {
            result.missing.add (str (original));
            continue;
        }
        if (source.isAChildOf (projectFolder))
            continue;
        if (! target.createDirectory())
        {
            error = "could not create " + target.getFullPathName();
            return false;
        }
        const auto stem = safety::uniqueName (source.getFileNameWithoutExtension().toStdString(), [&] (const std::string& n) {
            return target.getChildFile (str (n) + source.getFileExtension()).exists();
        });
        const auto copy = target.getChildFile (str (stem) + source.getFileExtension());
        if (! source.copyFileTo (copy))
        {
            error = "could not copy " + source.getFullPathName();
            return false;
        }
        relink[original] = copy.getFullPathName().toStdString();
        ++result.files;
    }
    return true;
}

namespace
{
// round 190wx (G-8): the mark of a folder a package was unpacked to (the zip's size and date), and the project in it
const char* const unpackedMarkName = ".lynx-unpacked";
juce::File projectInFolder (const juce::File& folder, const juce::File& zipFile, bool zippedBand);
} // namespace

juce::File extractZip (const juce::File& zipFile, const juce::File& destinationRoot, juce::String& error)
{
    juce::ZipFile zip (zipFile);
    if (zip.getNumEntries() == 0)
    {
        error = "not a project package (empty or not a zip file)";
        return {};
    }

    bool hasProject = false;
    for (int i = 0; i < zip.getNumEntries(); ++i)
        if (const auto* e = zip.getEntry (i); e != nullptr && (e->filename.endsWithIgnoreCase (ProjectFile::extension) || e->filename.endsWithIgnoreCase (".flp")
                                                         || e->filename.endsWithIgnoreCase (".flm")
                                                         || e->filename.containsIgnoreCase (".band/projectData")
                                                         || e->filename.containsIgnoreCase (".band/Alternatives/000/ProjectData")
                                                         || (zipFile.hasFileExtension ("band") && (e->filename == "projectData" || e->filename == "Alternatives/000/ProjectData"))
                                                         // (round 190jr: a BandLab .blx, or a zipped .blx holding its JSON)
                                                         || e->filename.endsWithIgnoreCase (".blx")
                                                         || (zipFile.hasFileExtension ("blx") && e->filename.endsWithIgnoreCase (".json"))))
            hasProject = true;
    if (! hasProject)
    {
        error = "the package has no project file (.lynx, .flp or .flm)";
        return {};
    }

    destinationRoot.createDirectory();
    // (round 190ic: a GarageBand song that arrived as one zipped file, "Song.band", unpacks into a "Song.band" folder)
    const auto zippedBand = zipFile.hasFileExtension ("band");
    // round 190wx (G-8): the same package opened again reuses the folder it was unpacked to (a mark inside names the
    // zip's size and date); it was unpacked into a new folder every time
    const auto stamp = juce::String (zipFile.getSize()) + "|" + juce::String (zipFile.getLastModificationTime().toMilliseconds());
    const auto legalName = juce::File::createLegalFileName (zipFile.getFileNameWithoutExtension());
    for (int k = 0; k < 64; ++k)
    {
        const auto earlier = destinationRoot.getChildFile (legalName + (k == 0 ? juce::String() : " (" + juce::String (k + 1) + ")") + (zippedBand ? ".band" : ""));
        if (! earlier.isDirectory())
            break;
        if (earlier.getChildFile (unpackedMarkName).loadFileAsString() == stamp)
            if (const auto project = projectInFolder (earlier, zipFile, zippedBand); project != juce::File())
                return project;
    }
    const auto folder = destinationRoot.getNonexistentChildFile (legalName, zippedBand ? ".band" : "", false);
    if (! folder.createDirectory())
    {
        error = "could not create " + folder.getFullPathName();
        return {};
    }
    // round 190wx (G-8): unpacked entry by entry with budgets. JUCE's uncompressTo wrote whatever the streams inflated
    // to: a 1 MB download wrote 1 GiB of zeros, and many entries can share one stream. One entry may not inflate past
    // its declared size, a large entry more than 200 times the package's size is a zip bomb, and the whole package may
    // unpack to 4 × its own size + 2 GB. Links (symlink entries) are not made. On a refusal the folder goes again.
    const auto zipBytes = std::max<juce::int64> (0, zipFile.getSize());
    const auto budget = zipBytes * 4 + (2048ll << 20);
    juce::int64 written = 0;
    auto refuse = [&] (const juce::String& why) {
        folder.deleteRecursively();
        error = juce::String (saferead::damaged (why.toStdString()).c_str());
        return juce::File();
    };
    std::vector<char> chunk (1 << 16);
    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto* e = zip.getEntry (i);
        if (e == nullptr || e->isSymbolicLink)
            continue;
        const auto name = e->filename.replaceCharacter ('\\', '/');
        if (name.isEmpty())
            continue;
        const auto target = folder.getChildFile (name);
        if (! target.isAChildOf (folder))
            continue; // (outside the folder: never written)
        if (name.endsWithChar ('/'))
        {
            target.createDirectory();
            continue;
        }
        const auto declared = (juce::int64) e->uncompressedSize;
        // (JUCE gives no packed size per entry: the whole package's size bounds it)
        if (declared > (64ll << 20) && declared / std::max<juce::int64> (1, zipBytes) > 200)
            return refuse ("the package holds a file that unpacks to more than 200 times its size (" + name + ")");
        if (written + declared > budget)
            return refuse ("the package unpacks to more than four times its size plus 2 GB");
        std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
        if (in == nullptr || ! target.getParentDirectory().createDirectory())
            continue;
        juce::String failed; // (the stream is closed before the folder goes: Windows keeps an open file)
        bool tooLarge = false;
        {
            juce::FileOutputStream out (target);
            if (out.failedToOpen())
                failed = "could not write " + target.getFullPathName();
            juce::int64 entryBytes = 0;
            while (failed.isEmpty())
            {
                const auto n = in->read (chunk.data(), (int) chunk.size());
                if (n <= 0)
                    break;
                entryBytes += n;
                written += n;
                if (entryBytes > declared || written > budget)
                {
                    tooLarge = true;
                    break;
                }
                if (! out.write (chunk.data(), (size_t) n))
                    failed = "could not write " + target.getFullPathName() + " (is the disk full?)";
            }
        }
        if (tooLarge)
            return refuse ("a file in the package is larger than the package says (" + name + ")");
        if (failed.isNotEmpty())
        {
            folder.deleteRecursively();
            error = failed;
            return {};
        }
    }
    folder.getChildFile (unpackedMarkName).replaceWithText (stamp);
    const auto project = projectInFolder (folder, zipFile, zippedBand);
    if (project == juce::File())
        error = "the package has no project file (.lynx, .flp or .flm)";
    return project;
}

namespace
{
juce::File projectInFolder (const juce::File& folder, const juce::File& zipFile, bool zippedBand)
{
    // (an FL Studio Mobile share-zip, round 182c: the .flm with its library tree, "My Samples/…", beside it)
    for (const auto* pattern : { "*.lynx", "*.flp", "*.flm", "*.blx" })
    {
        auto found = folder.findChildFiles (juce::File::findFiles, true, pattern);
        found.sort();
        if (! found.isEmpty())
            return found.getFirst();
    }
    // (round 190jr: a .blx that was a zip of its revision JSON: the JSON becomes "<name>.blx" beside its samples)
    if (zipFile.hasFileExtension ("blx"))
    {
        auto found = folder.findChildFiles (juce::File::findFiles, true, "*.json");
        found.sort();
        if (! found.isEmpty())
        {
            const auto blx = found.getFirst().getSiblingFile (juce::File::createLegalFileName (zipFile.getFileNameWithoutExtension()) + ".blx");
            if (found.getFirst().copyFileTo (blx))
                return blx;
        }
    }
    // (round 190ic: a GarageBand song, shared from GarageBand for iOS as a zip of its .band folder, or zipped itself)
    if (zippedBand && garageBandPackage (folder) == folder)
        return folder;
    auto bands = folder.findChildFiles (juce::File::findDirectories, true, "*.band");
    bands.sort();
    for (const auto& band : bands)
        if (garageBandPackage (band) == band)
            return band;
    return {};
}
} // namespace

juce::File garageBandPackage (const juce::File& file)
{
    for (auto f = file; f != juce::File() && f.getParentDirectory() != f; f = f.getParentDirectory())
        if (f.isDirectory() && f.hasFileExtension ("band")
            && (f.getChildFile ("projectData").existsAsFile() || f.getChildFile ("Alternatives/000/ProjectData").existsAsFile()))
            return f;
    return {};
}

juce::File defaultExtractRoot()
{
    return lynx::platform::documentsFolder().getChildFile ("LYNX/Projects/Unpacked");
}
} // namespace lynx::ProjectPackage
