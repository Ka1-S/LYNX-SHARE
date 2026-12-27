#include "ui/PortableUpdateInstall.h"
#include "engine/SafeText.h"
#include "ui/I18n.h"

#include <map>
#include <set>

namespace lynx::portableupdate
{
std::filesystem::path pathOf (const juce::File& file)
{
   #if JUCE_WINDOWS
    return std::filesystem::path (file.getFullPathName().toWideCharPointer());
   #else
    return std::filesystem::path (file.getFullPathName().toStdString());
   #endif
}

Unpacked unpack (const juce::File& zipFile, const juce::File& folder, const std::string& version, const std::string& from,
                 const std::function<bool()>& cancelled, const std::function<void (float)>& progress)
{
    Unpacked r;
    const auto failed = [&r] (const juce::String& forUser, const juce::String& forLog) {
        r.error = forUser, r.log = forLog;
        return r;
    };
    const auto unreadable = [&] (const juce::String& why) { return failed (tr ("the downloaded zip can't be read"), why); };
    juce::ZipFile zip (zipFile);
    const auto count = zip.getNumEntries();
    if (count <= 0 || count > 5000)
        return unreadable (juce::String (count) + " entries");
    // the names first: one that would leave the folder and nothing at all is unpacked
    std::map<std::string, int> entries;
    std::set<juce::String> seen;
    for (int i = 0; i < count; ++i)
    {
        const auto* e = zip.getEntry (i);
        std::string name;
        if (e == nullptr || e->isSymbolicLink || ! portable::relativeName (e->filename.toStdString(), name))
            return unreadable ("the name " + (e != nullptr ? e->filename : juce::String ("?")) + " is refused");
        if (name.empty())
            continue;
        if (! seen.insert (lynx::utf8text::toJuce (name).toLowerCase()).second)
            return unreadable (e->filename + " is in it twice");
        entries[name] = i;
    }
    std::vector<std::string> names;
    for (const auto& [name, i] : entries)
        names.push_back (name);
    const auto base = pathOf (folder);
    names = portable::wanted (names, base);
    if (names.empty() || names.back() != portable::programName)
        return unreadable ("no LYNX.exe in it");
    // room for the new files and for copies of the ones they replace
    juce::int64 fresh = 0, old = 0;
    for (const auto& n : names)
    {
        fresh += juce::jmax<juce::int64> (0, zip.getEntry (entries[n])->uncompressedSize);
        old += folder.getChildFile (lynx::utf8text::toJuce (n)).getSize();
    }
    if (fresh > (juce::int64) 4 << 30)
        return unreadable (juce::String (fresh >> 20) + " MB in it");
    if (const auto need = fresh + old + ((juce::int64) 32 << 20); folder.getBytesFreeOnVolume() < need)
        return failed (tr ("there isn't enough free space in {0}: {1} MB are needed", { folder.getFullPathName(), juce::String ((need + (1 << 20) - 1) >> 20) }),
                       juce::String (folder.getBytesFreeOnVolume() >> 20) + " MB free, " + juce::String (need >> 20) + " needed");

    const auto work = folder.getChildFile (portable::workFolderName), into = work.getChildFile ("new");
    // (left by an update before this one: a mark that stayed would call this one cut off)
    if (portable::stateOf (base) == portable::State::interrupted)
        return failed (tr ("it was interrupted, and {0} can't be put back yet: close other programs and start LYNX SHARE again", { lynx::utf8text::toJuce (portable::programName) }), "an earlier swap is not undone");
    for (const auto* name : { "swapping", "plan.txt", "plan.txt.part", "new", "old", "back" })
        work.getChildFile (name).deleteRecursively();
    if (work.getChildFile ("swapping").exists())
        return failed (tr ("can't write {0}", { work.getFullPathName() }), "the mark of an earlier update stays");
    juce::int64 done = 0;
    juce::HeapBlock<char> buffer (1 << 16);
    for (const auto& n : names)
    {
        const auto* e = zip.getEntry (entries[n]);
        const auto to = into.getChildFile (lynx::utf8text::toJuce (n));
        const std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (*e));
        const auto cantWrite = [&] (const juce::String& why) { return failed (tr ("can't write {0}", { to.getFullPathName() }), to.getFullPathName() + ": " + why); };
        if (in == nullptr)
            return unreadable ("no stream for " + e->filename);
        if (const auto made = to.getParentDirectory().createDirectory(); made.failed())
            return cantWrite (made.getErrorMessage());
        to.deleteFile();
        juce::FileOutputStream out (to);
        if (out.failedToOpen())
            return cantWrite (out.getStatus().getErrorMessage());
        juce::int64 written = 0;
        for (int got; (got = in->read (buffer, 1 << 16)) > 0;)
        {
            if (cancelled && cancelled())
            {
                r.cancelled = true;
                return r;
            }
            if (! out.write (buffer, (std::size_t) got))
                return cantWrite (out.getStatus().getErrorMessage());
            written += got, done += got;
            if (progress && fresh > 0)
                progress ((float) ((double) done / (double) fresh));
        }
        out.flush();
        if (out.getStatus().failed())
            return cantWrite (out.getStatus().getErrorMessage());
        if (written != e->uncompressedSize)
            return unreadable (e->filename + ": " + juce::String (written) + " of " + juce::String (e->uncompressedSize) + " bytes");
    }
    const auto ready = portable::prepare (base, names, version, from);
    if (! ready.ok)
        return failed (ready.inTheWay ? tr ("{0} is not a file of LYNX SHARE's. Move it out of the folder and try again", { folder.getChildFile (lynx::utf8text::toJuce (ready.file)).getFullPathName() })
                                      : tr ("can't write {0}", { work.getFullPathName() }),
                       lynx::utf8text::toJuce (ready.error));
    r.ok = true;
    return r;
}
} // namespace lynx::portableupdate
