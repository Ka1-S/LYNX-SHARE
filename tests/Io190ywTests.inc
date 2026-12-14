// Round 190yw (0.1.35 audit: file types, groove formats, audio device open, Ableton Link hint): the pure parts.
#include "platform/FileTypesTable.h"

#include <set>
#include <string>

// J-fileAssociation: one table for every OS (resources/file-types.tsv -> tools/make_file_types.py; the check script
// compares the installers / manifests). Here: the table the app itself registers from.
TEST (io190yw_file_types_owner_and_alternate)
{
    using namespace lynx::filetypes;
    std::set<std::string> owners, all;
    for (const auto& type : table)
    {
        const std::string ext = type.extension;
        CHECK (! ext.empty() && ext[0] != '.');
        CHECK (all.insert (ext).second); // (each extension once)
        if (type.owner)
        {
            owners.insert (ext);
            CHECK (std::string (type.progId) == ownerProgId);
        }
        else
            CHECK (std::string (type.progId) != ownerProgId); // another program's type never gets LYNX's project ProgID
        CHECK (std::string (desktopMimeTypes).find (std::string (type.mime) + ";") != std::string::npos);
    }
    // LYNX owns only its own formats: FL Studio, Live, DAWproject and MIDI files are only offered in "Open with"
    CHECK ((owners == std::set<std::string> { "lynx", "lynxpack" }));
    for (const auto* ext : { "flp", "als", "flm", "dawproject", "mid", "midi" })
        CHECK (all.count (ext) == 1);
    CHECK (all.count ("zip") == 0); // (every zip on the machine would offer LYNX)
}
