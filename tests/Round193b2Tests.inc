// Round 193b, second part (0.1.36): the JUCE-free parts of the reports of 26 December (#569-#576, #244).

#include "core/AppImageSwap.h"

// --- #576: the updated AppImage takes the old one's place
#if ! defined(_WIN32)
namespace round193b2
{
namespace fs = std::filesystem;
inline void put (const fs::path& p, const std::string& text) { std::ofstream (p, std::ios::binary) << text; }
inline std::string get (const fs::path& p)
{
    std::ifstream in (p, std::ios::binary);
    return { std::istreambuf_iterator<char> (in), {} };
}
struct Folder
{
    fs::path path = fs::temp_directory_path() / ("lynx-193b2-" + std::to_string (::getpid()));
    Folder() { fs::remove_all (path); fs::create_directories (path); }
    ~Folder()
    {
        std::error_code e;
        fs::permissions (path, fs::perms::owner_all, e);
        fs::remove_all (path, e);
    }
};
} // namespace round193b2

TEST (round193b2_576_the_new_appimage_takes_the_old_ones_place)
{
    using namespace round193b2;
    using namespace lynx::update;
    Folder folder;
    const auto current = folder.path / "LYNX 0.1.35-x86_64.AppImage";
    const std::string path = current.string(), staged = appImageStaged (path), kept = appImageKept (path);
    CHECK (staged == path + ".new" && kept == path + ".old");
    put (current, "old");
    fs::permissions (current, fs::perms (0750));
    put (staged, "new");
    fs::permissions (staged, fs::perms (0600)); // (as a download leaves it)
    std::ifstream running (current, std::ios::binary); // the mounted AppImage keeps reading its own file
    CHECK (swapAppImage (path, staged).ok);
    CHECK (get (current) == "new" && get (kept) == "old" && ! fs::exists (staged));
    CHECK ((fs::status (current).permissions() & fs::perms::all) == fs::perms (0750));
    CHECK (std::string (std::istreambuf_iterator<char> (running), {}) == "old");

    // a second update before the first was started: the version known to run stays the kept one
    put (staged, "newer");
    CHECK (swapAppImage (path, staged, false).ok);
    CHECK (get (current) == "newer" && get (kept) == "old");
    // the next one replaces the kept copy
    put (staged, "newest");
    CHECK (swapAppImage (path, staged).ok);
    CHECK (get (current) == "newest" && get (kept) == "newer");

    // a file that nobody could start gets the right to be started
    fs::permissions (current, fs::perms (0644));
    put (staged, "started");
    CHECK (swapAppImage (path, staged).ok);
    CHECK ((fs::status (current).permissions() & fs::perms::all) == fs::perms (0744));

    // through a link: the link stays and leads to the new version
    const auto link = folder.path / "LYNX.AppImage";
    fs::create_symlink (current, link);
    put (link.string() + ".new", "linked");
    CHECK (swapAppImage (link.string(), link.string() + ".new").ok);
    CHECK (fs::is_symlink (link) && get (current) == "linked" && get (link.string() + ".old") == "started");
}

TEST (round193b2_576_a_failed_swap_changes_nothing)
{
    using namespace round193b2;
    using namespace lynx::update;
    Folder folder;
    const std::string path = (folder.path / "LYNX.AppImage").string();
    put (path, "old");
    const auto none = swapAppImage (path, appImageStaged (path)); // (no new file)
    CHECK (! none.ok && ! none.error.empty() && get (path) == "old" && ! fs::exists (appImageKept (path)));
    CHECK (! swapAppImage ((folder.path / "gone.AppImage").string(), path).ok && get (path) == "old");
    if (::geteuid() != 0) // (root writes everywhere)
    {
        put (appImageStaged (path), "new");
        fs::permissions (folder.path, fs::perms (0500));
        const auto refused = swapAppImage (path, appImageStaged (path));
        fs::permissions (folder.path, fs::perms (0700));
        CHECK (! refused.ok && get (path) == "old" && get (appImageStaged (path)) == "new" && ! fs::exists (appImageKept (path)));
    }
}
#endif

TEST (round193b2_576_the_version_in_the_file_name)
{
    using namespace lynx::update;
    CHECK (appImageName ("/a/LYNX-0.1.35-beta-x86_64.AppImage", "0.1.36-beta") == AppImageName::other);
    CHECK (appImageName ("/a/LYNX-0.1.36-beta-x86_64.AppImage", "0.1.36") == AppImageName::same);
    CHECK (appImageName ("/a/LYNX-0.1.35.1-beta-x86_64.AppImage", "0.1.35") == AppImageName::other);
    CHECK (appImageName ("LYNX-0.1.35.1-beta-x86_64.AppImage", "0.1.35.1-beta") == AppImageName::same);
    // (a folder's version is not the file's; x86_64 is none)
    CHECK (appImageName ("/opt/0.1.30/LYNX-x86_64.AppImage", "0.1.36") == AppImageName::none);
    CHECK (appImageName ("/home/u/AppImages/lynx_share.appimage", "0.1.36") == AppImageName::none);
    CHECK (appImageName ("", "0.1.36") == AppImageName::none && appImageName ("LYNX-0.1.35.AppImage", "") == AppImageName::none);
}

TEST (round193b2_576_the_note_says_where_the_new_one_is)
{
    using namespace lynx::update;
    AppImageNote note;
    note.version = "0.1.36-beta";
    note.from = "0.1.35.1";
    note.oldCopy = "/a/LYNX.AppImage.old";
    note.inPlace = true;
    CHECK (parseAppImageNote (formatAppImageNote (note)).inPlace && parseAppImageNote (formatAppImageNote (note)).oldCopy == note.oldCopy);
    // (as 0.1.35.1 writes it: the new file lies beside the old one)
    CHECK (! parseAppImageNote ("version=0.1.36-beta\nfrom=0.1.35.1\nrollback=0\nold=/a/LYNX.AppImage\n").inPlace);
}

// --- #573: Alt+Shift+L (Ctrl+L until round 194t) gives the selected empty Playlist tracks their mixer tracks
TEST (round193b2_573_empty_tracks_get_their_insert)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.playlist.clear();
    s.playlistTracks.assign (6, {});
    s.playlistTracks[2].name = "Vocals";
    CHECK (autolink::linkEmptyTracks (s, { 1, 2 }) == 0); // (the switch is off)
    CHECK (autolink::linkedInsertOf (s, 1) < 0);
    s.linkTracksToMixer = true;
    // a clip on track 5: that one is not empty
    Clip clip;
    clip.kind = ClipKind::pattern;
    clip.track = 4;
    clip.length = 4 * ppq;
    s.playlist.push_back (clip);
    CHECK (autolink::linkEmptyTracks (s, { 1, 2, 4, 2, -1 }) == 2);
    CHECK (autolink::linkedInsertOf (s, 1) == 2);
    CHECK (autolink::linkedInsertOf (s, 2) == 3);
    CHECK (s.mixer.size() > 3 && s.mixer[3].name == "Vocals");
    CHECK (s.playlistTracks[1].name.empty()); // (the first clip still names it)
    const auto once = s;
    CHECK (autolink::linkEmptyTracks (s, { 1, 2 }) == 0); // (both have theirs)
    CHECK (s.mixer.size() == once.mixer.size());
}

// --- #574: FL's two colours for an effect's mix level only in a theme made for FL
TEST (round193b2_574_only_an_fl_theme_keeps_two_colours)
{
    using namespace lynx::themes;
    for (const auto& theme : builtInThemes())
        CHECK (! theme.flColours);
    Spec fl;
    CHECK (parseFlTheme ("Hue=0\r\nSaturation=0\r\nLightness=-180\r\nHighlight=4494075\r\n", "FL", fl) && fl.flColours);
    CHECK (! fl.isDefaultLook());
}
