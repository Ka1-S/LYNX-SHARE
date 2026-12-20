// Round 191j (0.1.35, issues #531 / #532 / #533): the JUCE-free parts. The JUCE parts (fix 470: names that are not UTF-8 in a
// folder listing; fix 471: a shortcut with a menu open; the Note inspector's "Infinite") run in --selftest "round191j".

#include <cstdio>
#include <filesystem>

#include "core/ExtrasDefaults.h"
#include "core/InputExtras.h"
#include "core/LynxExtras.h"
#include "core/Lv2Path.h"
#include "core/NoLength.h"
#include "core/SearchIndex.h"
#include "core/Utf8Text.h"

#if ! defined(_WIN32)
 #include <fcntl.h>
 #include <unistd.h>
#endif

// #532: the names that crashed 0.1.34 (Latin-1 / CP1252 bytes) are not UTF-8; the Browser's own listing (macOS) skips them
TEST (issues191j_latin1_names_are_not_utf8)
{
    using namespace lynx;
    CHECK (! utf8text::valid ("Voil\xe0 take.wav"));      // 0xE0 + ASCII: JUCE decoded the text's end there
    CHECK (! utf8text::valid ("\x80 euro.wav"));          // CP1252's euro sign
    CHECK (! utf8text::valid ("\xc0\x80 overlong.wav"));  // an overlong NUL
    CHECK (! utf8text::valid ("\xe1\x80 two of three")); // a cut sequence
    CHECK (utf8text::valid ("Voil\xc3\xa0 take.wav"));    // the same name in UTF-8
#if ! defined(_WIN32)
    const auto dir = std::filesystem::temp_directory_path() / ("lynx191j-names-" + std::to_string ((long) ::getpid()));
    std::filesystem::create_directories (dir);
    int notUtf8Made = 0; // (round 191f: macOS's APFS refuses a name that is not UTF-8 (EILSEQ): nothing to skip there)
    for (const char* name : { "Voil\xe0 take.wav", "ok.wav", "Voil\xc3\xa0 take.wav" })
        if (const auto fd = ::open ((dir.string() + "/" + name).c_str(), O_CREAT | O_WRONLY, 0644); fd >= 0)
        {
            ::close (fd);
            notUtf8Made += utf8text::valid (name) ? 0 : 1;
        }
    int skipped = 0;
    const auto names = search::listFolderNames (dir.string(), nullptr, &skipped);
    CHECK (names.size() == 2);
    CHECK (skipped == notUtf8Made);
#if defined(__linux__)
    CHECK (notUtf8Made == 1); // (Linux keeps any bytes: the case #532 met)
#endif
    std::error_code ec;
    std::filesystem::remove_all (dir, ec);
#endif
}

// #532: /usr/lib64 -> /usr/lib (Arch, CachyOS, Fedora): the LV2 folders are read once
TEST (issues191j_lv2_folders_through_a_link_once)
{
    using namespace lynx;
    CHECK ((lv2path::distinctFolders ({ "/nowhere/a", "/nowhere/b", "/nowhere/a" }) == std::vector<std::string> { "/nowhere/a", "/nowhere/b" }));
    CHECK (lv2path::distinctFolders ({}).empty());
#if ! defined(_WIN32)
    const auto root = std::filesystem::temp_directory_path() / ("lynx191j-lv2-" + std::to_string ((long) ::getpid()));
    std::filesystem::create_directories (root / "lib" / "lv2" / "x.lv2");
    std::filesystem::create_directories (root / "other" / "lv2");
    std::error_code ec;
    std::filesystem::create_directory_symlink ("lib", root / "lib64", ec); // (relative, as Arch's)
    CHECK (! ec);
    const auto lib = (root / "lib" / "lv2").string(), lib64 = (root / "lib64" / "lv2").string(), other = (root / "other" / "lv2").string();
    CHECK ((lv2path::distinctFolders ({ lib, lib64, other }) == std::vector<std::string> { lib, other }));
    CHECK ((lv2path::distinctFolders ({ lib64, lib }) == std::vector<std::string> { lib64 })); // (the first spelling kept)
    CHECK ((lv2path::distinctFolders ({ lib, lib + "/" }) == std::vector<std::string> { lib }));
    std::filesystem::remove_all (root, ec);
#endif
}

// #533: which keys an open menu hands on; FL keeps them all in the menu, the LYNX extra (on, off in FL-exact) hands on shortcuts
TEST (issues191j_menu_hands_on_shortcuts)
{
    using namespace lynx;
    using inputextras::menuKeyLeaves;
    //                       ctrl   cmd    alt    F-key  mapped extra
    CHECK (menuKeyLeaves (true, false, false, false, true, true));   // Ctrl+Z
    CHECK (menuKeyLeaves (false, true, false, false, true, true));   // Cmd+F (macOS)
    CHECK (menuKeyLeaves (false, false, true, false, true, true));   // Alt+F4
    CHECK (menuKeyLeaves (false, false, false, true, true, true));   // F9 (Mixer)
    CHECK (! menuKeyLeaves (false, false, false, false, true, true)); // a plain key: the menu's (letters, Delete as in FL)
    CHECK (! menuKeyLeaves (true, false, false, false, false, true)); // no action for it
    CHECK (! menuKeyLeaves (true, false, false, true, true, false));  // the extra off: FL's way
    CHECK (extras::defaultOn ("menus.shortcutsClose") && ! extras::flExactOn ("menus.shortcutsClose"));
    CHECK (inputextras::menuShortcuts == extras::defaultOn ("menus.shortcutsClose"));
    bool listed = false;
    for (const auto& item : extras::items)
        if (item.id == std::string_view ("menus.shortcutsClose"))
            listed = item.note.ends_with ("Its only switch is here.") && extras::uiKeyOf (item) == "menuShortcutsClose";
    CHECK (listed);
}

// #531: FL's "Infinite" duration = a note of no length (FL 2026: Duration wheel at 0 -> "Infinite", the pill after Accept)
TEST (issues191j_infinite_is_no_length)
{
    using namespace lynx;
    Note n;
    n.start = 96;
    n.key = 48;
    n.length = 12;
    n.velocity = 0.5f;
    CHECK (! nolength::is (n));
    CHECK (nolength::setInfinite (n, true));
    CHECK (nolength::is (n) && n.held && n.length == ticksPerStep && n.start == 96 && n.key == 48 && n.velocity == 0.5f);
    CHECK (! nolength::setInfinite (n, true)); // (already)
    CHECK (nolength::setInfinite (n, false));
    CHECK (! nolength::is (n) && ! n.held && n.length == ticksPerStep && n.start == 96);
    CHECK (! nolength::setInfinite (n, false));

    Note s; // a slide note: FL's slide of no length (core/StepSlide.h)
    s.slide = true;
    s.length = 3 * ticksPerStep;
    CHECK (nolength::setInfinite (s, true) && stepslide::is (s) && s.length == 1);
    CHECK (nolength::setInfinite (s, false) && ! s.held && s.slide && s.length == ticksPerStep);
}
