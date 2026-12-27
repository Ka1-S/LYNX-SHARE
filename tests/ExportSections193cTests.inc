// Round 193c (discussion #404): the ticks of the sections an export writes, and "$section" in the file name.

#include "core/ExportNaming.h"
#include "core/VideoTrack.h"

TEST (exportsections193c_ticks_leave_sections_out)
{
    using namespace lynx::exportopts;
    auto song = exportsections190ap::song (false); // Start, Verse, Marker N, Drop
    Options o;
    o.sections = true;
    CHECK (exportSections (song, o) == allSections (song, o)); // (every marker comes in ticked)
    CHECK (allSections (song, o).size() == 4 && fileCount (song, o) == 4);

    tickSections (song, o, { false, true, false, true });
    CHECK (song.startNotExported());
    const auto left = exportSections (song, o);
    CHECK (left.size() == 2 && left[0].name == "Verse" && left[1].name == "Drop: A/B?");
    CHECK (allSections (song, o).size() == 4 && exportsSections (song, o) && fileCount (song, o) == 2);
    // two markers at the drop are one section: taking the first one away doesn't tick the place again
    tickSections (song, o, { false, true, false, false });
    auto& markers = song.markers();
    markers.erase (std::find_if (markers.begin(), markers.end(), [] (const lynx::Marker& m) { return m.name == "Drop: A/B?"; }));
    CHECK (exportSections (song, o).size() == 1);

    // a new marker comes in ticked, the others keep theirs
    lynx::Marker added;
    added.tick = 3 * (std::int64_t) lynx::ppq * song.beatsPerBar + 10;
    added.name = "New";
    song.addMarker (added);
    const auto withNew = exportSections (song, o);
    CHECK (withNew.size() == 2 && withNew[1].name == "New");

    // no tick at all: still an export by sections (of nothing), never the whole song in one file by accident
    tickSections (song, o, std::vector<bool> (allSections (song, o).size(), false));
    CHECK (exportsSections (song, o) && exportSections (song, o).empty() && fileCount (song, o) == 0);

    // another arrangement has its own ticks; a copy takes them along
    const auto copy = song.addArrangement ("Copy", true);
    CHECK (song.currentArrangement == copy && song.startNotExported() && exportSections (song, o).empty());
    tickSections (song, o, std::vector<bool> (allSections (song, o).size(), true));
    CHECK (! song.startNotExported() && exportSections (song, o).size() == allSections (song, o).size());
    song.selectArrangement (0);
    CHECK (song.startNotExported() && exportSections (song, o).empty());

    // the Sections lane's own ticks
    song.selectArrangement (copy);
    const auto bar = (std::int64_t) lynx::ppq * song.beatsPerBar;
    song.sections() = { { 0, bar, "Rain", 0, 1 }, { bar, bar, "", 0, 2 }, { 4 * bar, bar, "Rain", 0, 3 } };
    o.songSections = true;
    tickSections (song, o, { true, false, true });
    CHECK (exportSections (song, o).size() == 2 && ! song.sections()[0].notExported && song.sections()[1].notExported);
    CHECK (! song.startNotExported() && std::none_of (song.markers().begin(), song.markers().end(), [] (const lynx::Marker& m) { return m.notExported; }));
}

TEST (exportsections193c_names_with_section)
{
    using namespace lynx::exportopts;
    using List = std::vector<std::string>;
    const auto names = [] (const std::string& base, const List& sections) {
        std::vector<Section> list;
        for (const auto& s : sections)
            list.push_back ({ s, 0, 1 });
        return sectionFileNames (base, list);
    };
    // without the wildcard: as before
    CHECK (names ("Song", { "Intro", "Drop: A/B?" }) == (List { "Song - 01 Intro", "Song - 02 Drop_ A_B_" }));
    CHECK (names ("$section", { "Footsteps", "Door slam", "Rain" }) == (List { "Footsteps", "Door slam", "Rain" }));
    CHECK (names ("Film_$Section_v2", { "Rain" }) == (List { "Film_Rain_v2" }));
    // the same name twice gets a number, also when only its case differs or when the number itself is a name
    CHECK (names ("$section", { "Rain", "Rain", "rain" }) == (List { "Rain", "Rain 2", "rain 3" }));
    CHECK (names ("$section", { "Rain", "Rain 2", "Rain" }) == (List { "Rain", "Rain 2", "Rain 3" }));
    CHECK (names ("$section", { "Rain", "Rain", "Rain 2" }) == (List { "Rain", "Rain 3", "Rain 2" })); // (its own name first)
    CHECK (names ("$section", { "Rain 2", "Rain", "Rain", "Rain 2" }) == (List { "Rain 2", "Rain", "Rain 3", "Rain 2 2" }));
    CHECK (names ("$section", { "Door/slam", "Door_slam", "Door:slam 2" }) == (List { "Door_slam", "Door_slam 3", "Door_slam 2" }));
    // what Windows and macOS take for the same file: capitals with accents, Greek, Cyrillic, one accent written in two ways
    CHECK (names ("$section", { "\xc3\x84ther", "\xc3\xa4ther" }) == (List { "\xc3\x84ther", "\xc3\xa4ther 2" }));
    CHECK (names ("$section", { "\xd0\x94\xd0\xbe\xd0\xb6\xd0\xb4\xd1\x8c", "\xd0\xb4\xd0\xbe\xd0\xb6\xd0\xb4\xd1\x8c" })[1] == "\xd0\xb4\xd0\xbe\xd0\xb6\xd0\xb4\xd1\x8c 2");
    CHECK (names ("$section", { "\xce\x89\xcf\x87\xce\xbf\xcf\x82", "\xce\xae\xcf\x87\xce\xbf\xcf\x83" })[1] == "\xce\xae\xcf\x87\xce\xbf\xcf\x83 2");
    CHECK (names ("$section", { "Caf\xc3\xa9", "Cafe\xcc\x81" })[1] == "Cafe\xcc\x81 2");
    CHECK (names ("$section", { "\xe9\x9b\xa8", "\xe9\xa2\xa8" }) == (List { "\xe9\x9b\xa8", "\xe9\xa2\xa8" }));
    // characters no file can have, also when they make two names the same
    CHECK (names ("$section", { "A/B", "A:B", "Who?", "..\\x" }) == (List { "A_B", "A_B 2", "Who_", ".._x" }));
    CHECK (names ("$section", { "CON" }) == (List { "_CON" }));
    // a name longer than a file's keeps its number
    const auto longNames = names ("$section", { std::string (300, 'x'), std::string (300, 'x') });
    CHECK (longNames.size() == 2 && longNames[0] != longNames[1] && longNames[1].size() <= 180 && longNames[1].substr (longNames[1].size() - 2) == " 2");
    // the names don't depend on the ticks
    auto ticked = std::vector<Section> { { "Rain", 0, 1, false }, { "Rain", 1, 2, true } };
    CHECK (sectionFileNames ("$section", ticked)[1] == "Rain 2");
    // stems: "$track" stays for each stem, and without it the stem is added after the section
    CHECK (names ("$section $track", { "Rain" }) == (List { "Rain $track" }));
    CHECK (stemFileName (names ("$section", { "Rain" })[0], 3, "Bass", ".wav") == "Rain - 3 Bass.wav");
}

TEST (exportsections193c_empty_names_fall_back)
{
    using namespace lynx::exportopts;
    auto song = exportsections190ap::song();
    const auto bar = (std::int64_t) lynx::ppq * song.beatsPerBar;
    song.sections() = { { 0, bar, "Rain", 0, 1 }, { bar, bar, "", 0, 2 }, { 2 * bar, bar, "  ", 0, 3 }, { 3 * bar, bar, "...", 0, 4 } };
    Options o;
    o.songSections = true;
    CHECK (sectionFileNames ("$section", allSections (song, o)) == (std::vector<std::string> { "Rain", "Section 2", "Section 3", "Section 4" }));
}

TEST (exportsections193c_section_wildcard_in_the_file_name)
{
    using namespace lynx::exportnaming;
    Context c;
    c.project = "Film";
    // one file: "Song"; one per section: it stays for each section's file
    CHECK (resolve ("$project $section", c) == "Film Song");
    CHECK (resolve ("$project $section", c, false, true) == "Film $section");
    CHECK (resolve ("$section - $track", c, true, true) == "$section - $track");
    CHECK (resolve ("$section - $track", c, true) == "Song - $track");
    CHECK (hasSectionWildcard ("a $Section") && ! hasSectionWildcard ("a $sect") && ! hasSectionWildcard ("$track"));
    CHECK (substituteOnly ("$project $section", c, "section") == "$project Song"); // (the other wildcards stay)
}

// The video window's strip (discussion #404): the frame's number, and a step to the next or the previous frame
TEST (videostrip193c_steps_show_each_frame_once)
{
    using namespace lynx;
    for (int r = 0; r < vtime::rateCount; ++r)
        for (const auto start : { 0.0, 3600.0 })
            for (const auto bpm : { 120.0, 21.0, 387.3 })
            {
                Song song;
                song.bpm = bpm;
                song.video.rate = vtime::rateAt (r);
                song.video.startTimecode = start;
                const auto number = [&] (std::int64_t tick) { return videotrack::frameNumber (song.video, song.secondsForTicks (tick)); };
                CHECK (number (0) == 0);
                auto tick = std::int64_t (0);
                auto wrong = 0;
                for (int i = 1; i <= 1900; ++i) // (over a minute at 30 fps: past the first dropped numbers)
                {
                    tick = videotrack::stepFrames (song, tick, 1);
                    wrong += number (tick) != i || number (tick - 1) != i - 1; // (the first tick that shows it)
                }
                for (int i = 1899; i >= 0; --i)
                {
                    tick = videotrack::stepFrames (song, tick, -1);
                    wrong += number (tick) != i;
                }
                CHECK (wrong == 0);
                CHECK (tick == 0 && videotrack::stepFrames (song, 0, -1) == 0); // (nothing before the song)
                CHECK (number (videotrack::stepFrames (song, videotrack::stepFrames (song, 0, 100) + 1, -1)) == 99); // (from inside a frame)
            }
}

TEST (videostrip193c_the_number_counts_pictures_not_timecode)
{
    using namespace lynx;
    VideoSettings v;
    v.rate = { 30000, 1001, true };
    v.startTimecode = 3600.0;
    // 61.0 s after the start: 1828 pictures (the timecode, which leaves out two numbers in the first minute, shows 01:01:01;00)
    CHECK (videotrack::frameNumber (v, 61.0) == 1828);
    v.rate = { 25, 1, false };
    CHECK (videotrack::frameNumber (v, 2.0) == 50);
    CHECK (videotrack::frameNumber (v, 1.999) == 49);
}
