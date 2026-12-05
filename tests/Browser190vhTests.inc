// Round 190vh (issue #375 follow-up, HalanoSiblee): the Sampler loaded .m4a files but the Browser did not list them. Every
// list of the audio files LYNX can load is core/SampleFiles.h's sampleFileExtensions.
#include "core/BrowserView.h"
#include "core/SampleFiles.h"
#include "core/SimpleTracks.h"

#include <set>

TEST (browser190vh_the_browser_lists_every_sample_extension_including_m4a_and_aac)
{
    using namespace lynx;
    for (const auto e : sampleFileExtensions)
    {
        const std::string name = "x." + std::string (e);
        CHECK (browserview::listed (name, browserview::ContentFilter::audio));
        CHECK (browserview::listed (name, browserview::ContentFilter::samples));
        CHECK (browserview::listed (name, browserview::ContentFilter::all));
        CHECK (! (browserview::listed (name, browserview::ContentFilter::projects)));
        CHECK (browserview::typeChosen (name, { std::string (e) }));
    }
    CHECK (browserview::listed ("Song.M4A", browserview::ContentFilter::audio));
    CHECK (browserview::listed ("clip.aac", browserview::ContentFilter::audio));
    CHECK (! browserview::listed ("notes.txt", browserview::ContentFilter::all));
}

TEST (browser190vh_the_file_types_menu_audio_group_equals_the_single_list)
{
    using namespace lynx;
    const std::set<std::string> source (sampleFileExtensions.begin(), sampleFileExtensions.end());
    bool found = false;
    for (const auto& g : browserview::typeGroups())
        if (std::string (g.name) == "Audio")
        {
            found = true;
            CHECK ((std::set<std::string> (g.extensions.begin(), g.extensions.end())) == (source));
            CHECK ((g.extensions.size()) == (source.size()));
        }
    CHECK (found);
}

TEST (browser190vh_chooser_wildcard_and_extension_list_equal_the_single_list)
{
    using namespace lynx;
    const auto split = [] (const std::string& s, const std::string& strip) {
        std::set<std::string> out;
        std::size_t at = 0;
        while (at <= s.size())
        {
            auto end = s.find (';', at);
            if (end == std::string::npos)
                end = s.size();
            auto part = s.substr (at, end - at);
            if (part.rfind (strip, 0) == 0)
                part = part.substr (strip.size());
            out.insert (part);
            at = end + 1;
        }
        return out;
    };
    const std::set<std::string> source (sampleFileExtensions.begin(), sampleFileExtensions.end());
    CHECK ((split (sampleFileWildcard(), "*.")) == (source));
    CHECK ((split (sampleFileExtensionList(), "")) == (source));
    CHECK (isSampleExtension ("M4A") && isSampleExtension (".aac"));
}

TEST (browser190vh_the_simple_folder_plan_keeps_m4a_and_aac_audio)
{
    using namespace lynx;
    const auto plan = simpletracks::folderPlan ({ "/p/a.m4a", "/p/b.AAC", "/p/c.wav", "/p/d.speech", "/p/e.txt" });
    CHECK ((plan.size()) == (3u));
}
