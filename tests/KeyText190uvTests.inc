// Round 190uv (issue #393): every text naming a key shows the platform's key (core/KeyText.h). A Mac showed "Search (Ctrl+F)"
// in the Browser, "Ctrl+..." in Settings, hints and tooltips. These tests format texts for macOS, Windows and Linux on any
// machine; the app check (--round190uvtest, --selftest "round190uv") formats the live app's texts (tr(), menus, the key map).

namespace keytext190uv
{
using lynx::modmap::Os;
using namespace lynx::keytext;

bool hasWord (const std::string& s, const char* w)
{
    const auto n = std::strlen (w);
    auto isWord = [] (char c) { return std::isalnum ((unsigned char) c) || c == '_'; };
    for (auto at = s.find (w); at != std::string::npos; at = s.find (w, at + 1))
        if ((at == 0 || ! isWord (s[at - 1])) && (at + n >= s.size() || ! isWord (s[at + n])))
            return true;
    return false;
}

const lynx::oskeys::Platform mac { Os::mac, lynx::oskeys::Desktop::none };

// The texts that name a key-map action's default key in words and may keep it (the platform's names come from tr()).
// Everything else that names an action's key takes it from the key map: trKeys ("... ({0})", { ui::keytext::action (id) }).
struct Allowed
{
    const char* english;
    bool flDefault; // a description of FL Studio's default key (checked below: that key stays a default on every platform)
};
const Allowed allowed[] = {
    // Settings › LYNX extras: what FL Studio does with its default keys, and what the extra changes
    { "Alt+M toggles: pressed again, it unmutes (LYNX)", true },
    { "Zoom keys: LYNX's anchor, and Shift+5 again goes back (LYNX)", true },
    { "Ctrl+V pastes files copied in the file manager (LYNX)", true },
    // the keys a window reads itself (not key-map actions; Ctrl there is ⌘ on a Mac: the code reads the command key)
    { "Cut the selection (Ctrl+X)", false },          // audio editor
    { "Copy the selection (Ctrl+C)", false },
    { "Paste at the cursor, or over the selection (Ctrl+V)", false },
    { "Keep only the selection (Ctrl+Del)", false }, // (round 190yq: Edison's Trim key, read by the audio editor)
    { "Copy the reference audio first (Ctrl+C in any audio editor), then open Match spectrum.", false },
    { "Ctrl+F finds a setting on every page and outlines it; Enter goes to the next match.", false }, // Settings window
    { "Find a setting (Ctrl+F)", false },
    { "Previous match (Shift+Enter, Shift+F3)", false },
    { "Moves the item up in the menu (Alt+Up)", false }, // Customize › Menus
    { "Moves the item down in the menu (Alt+Down)", false },
    { "Pen: drag draws the curve freehand, thinned when you let go  [Select tool] drag selects points  [Del] deletes them  [Ctrl+C/V] copy, paste", false },
    { "Range on one automation lane: Delete, Ctrl+X / C / V, Ctrl+B duplicates; right-click for more; Esc clears it", false },
    { "Range on {0} track(s): Delete, Ctrl+X / C / V, Ctrl+B duplicates, Ctrl+E splits; right-click for more; Esc clears it", false },
    { "Edit (Ctrl+E here): the typing keys write notes at the cursor; off, they only play", false }, // tracker
    { "Keys: Z-M / Q-P notes (the typing keyboard), 1 OFF, 0-9 A-F values, Del clear, Insert / Backspace rows, Tab next track, Ctrl+Up/Down transpose, Space play", false },
    { "Add a note column (Alt+Right)", false },
    { "Apply (Ctrl+Enter)", false }, // video effect editors
    // the Clip-launch layout's own fixed keys (core/SessionKeys.h; MIDI Map Mode's has none on a Mac: oskeysui::withoutMacMidiMapKey)
    { "MIDI Map Mode: click an element, then move a control on your MIDI device (Ctrl+M ends it)", false },
    { "Key Map Mode: click an element, then press a computer key (Ctrl+K ends it)", false },
    { "Key Map Mode: map computer keys to clips, scenes, buttons and controls (Ctrl+K)", false },
    { "MIDI Map Mode: map MIDI controls to clips, scenes, buttons and controls (Ctrl+M)", false },
    // Settings › General › Shortcut set (round 190vq, #412): what the other set's keys are, as written (not the user's key map)
    { "FL Studio's keys, or Ableton Live's and REAPER's Ctrl+D for Duplicate (Deselect moves to Ctrl+Shift+A). Shortcuts you changed yourself stay.", false },
    // an example of what to type in the search box
    { "Search an action or a key (e.g. \"Ctrl+L\")", false },
};

bool isAllowed (const std::string& english, bool* flDefault = nullptr)
{
    for (const auto& a : allowed)
        if (english == a.english)
        {
            if (flDefault != nullptr)
                *flDefault = a.flDefault;
            return true;
        }
    return false;
}

bool isAllowedPrefix (const std::string& english, bool* flDefault)
{
    // (long texts: matched by their first 120 characters, so a later sentence can change)
    for (const auto& a : allowed)
        if (english.compare (0, 120, std::string (a.english).substr (0, 120)) == 0)
        {
            *flDefault = a.flDefault;
            return true;
        }
    return false;
}

// the LYNX extras' long FL descriptions ("In FL Studio ..."): named by their key and checked like the allowed ones
bool isFlExtraDescription (const std::string& file, const std::string& english)
{
    return file == "LynxExtras.h" && ! chordsIn (english).empty();
}

std::map<std::string, std::string> table (const std::string& lang)
{
    std::vector<std::string> duplicates;
    return i18ntest::parseTable (i18ntest::readFile ("resources/i18n/" + lang + ".txt"), duplicates);
}

const char* const languages[] = { "pt-BR", "es", "fr", "de", "it", "ru", "pl", "tr", "ja", "ko", "zh-Hans", "zh-Hant", "id", "nl" };
} // namespace keytext190uv

TEST (keytext190uv_chord_labels_per_platform)
{
    using namespace keytext190uv;
    using lynx::keys::Chord;
    namespace k = lynx::keys;
    // Windows and Linux: the key map's own names, as before
    for (const auto os : { Os::windows, Os::linuxOs })
    {
        CHECK (chordLabel ({ 'F', k::ctrl }, os) == "Ctrl+F");
        CHECK (chordLabel ({ k::space, (std::uint8_t) (k::ctrl | k::shift) }, os) == "Ctrl+Shift+Space");
        CHECK (chordLabel ({ k::up, k::alt }, os) == "Alt+Up");
        CHECK (chordLabel ({ k::f5, k::none }, os) == "F5");
    }
    // macOS: Apple's menu style with FL for Mac's keys (Ctrl -> ⌘, Alt -> ⌥; order ⌥⇧⌘)
    CHECK (chordLabel ({ 'F', k::ctrl }, Os::mac) == "\xe2\x8c\x98" "F");                                          // ⌘F
    CHECK (chordLabel ({ k::space, (std::uint8_t) (k::ctrl | k::shift) }, Os::mac) == "\xe2\x87\xa7\xe2\x8c\x98Space"); // ⇧⌘Space
    CHECK (chordLabel ({ 'Q', (std::uint8_t) (k::ctrl | k::alt) }, Os::mac) == "\xe2\x8c\xa5\xe2\x8c\x98Q");            // ⌥⌘Q
    CHECK (chordLabel ({ k::up, k::alt }, Os::mac) == "\xe2\x8c\xa5\xe2\x86\x91");                                     // ⌥↑
    CHECK (chordLabel ({ k::backspace, k::none }, Os::mac) == "\xe2\x8c\xab");                                         // ⌫
    CHECK (chordLabel ({ k::f5, k::none }, Os::mac) == "F5");
    CHECK (chordLabel ({}, Os::mac).empty());
    // read back, in both styles
    for (const auto os : { Os::windows, Os::linuxOs, Os::mac })
        for (const Chord c : { Chord { 'F', k::ctrl }, Chord { k::up, k::alt }, Chord { 'S', (std::uint8_t) (k::ctrl | k::shift) }, Chord { k::enter, k::ctrl },
                               Chord { k::f3, k::shift }, Chord { k::numpadPlus, k::none }, Chord { k::tab, k::shift } })
        {
            CHECK (parseLabel (chordLabel (c, os), os) == c);
            CHECK (parseLabel (lynx::keys::toString (c), os) == c);
        }
    CHECK (! parseLabel ("Ctrl+click", Os::mac).isValid());
}

TEST (keytext190uv_platform_text_mac_windows_linux)
{
    using namespace keytext190uv;
    const auto cmd = std::string ("\xe2\x8c\x98"), opt = std::string ("\xe2\x8c\xa5"), shift = std::string ("\xe2\x87\xa7");
    const std::pair<const char*, std::string> cases[] = {
        { "Search (Ctrl+F)", "Search (" + cmd + "F)" },
        { "Ctrl+click or Ctrl+Shift+click: add or remove", cmd + "+click or " + cmd + "+Shift+click: add or remove" }, // gestures: FL for Mac's
        { "[RMB] delete  [Ctrl][LMB] select  [Alt] no snap", "[RMB] delete  [" + cmd + "][LMB] select  [" + opt + "] no snap" },
        { "Alt+Up/Down moves", opt + "\xe2\x86\x91/\xe2\x86\x93 moves" },
        { "Range: Delete, Ctrl+X / C / V, Ctrl+B duplicates", "Range: Delete, " + cmd + "X / C / V, " + cmd + "B duplicates" },
        { "Previous match (Shift+Enter, Shift+F3)", "Previous match (" + shift + "\xe2\x86\xa9, " + shift + "F3)" },
        { "Shift+click / drag", "Shift+click / drag" },
        { "[Ctrl+C/V] copy, paste", "[" + cmd + "C/V] copy, paste" },
        { "1..0 / Ctrl+1..0", "1..0 / " + cmd + "1..0" },
        { "drag (Ctrl: fine), wheel, Alt+click resets", "drag (" + cmd + ": fine), wheel, " + opt + "+click resets" },
        { "Hold Alt to snap", "Hold " + opt + " to snap" },
        { "Alt solo selected track(s)", "Alt solo selected track(s)" }, // FL's name, not a key
        { "Chain Selector Filters MIDI Ctrl", "Chain Selector Filters MIDI Ctrl" },
        { "Alternate pluck mode", "Alternate pluck mode" },
        { "Control the volume (Ctrl+Z undoes)", "Control the volume (" + cmd + "Z undoes)" },
    };
    for (const auto& [english, macText] : cases)
    {
        CHECK (platformText (english, Os::mac) == macText);
        CHECK (platformText (english, Os::windows) == english);
        CHECK (platformText (english, Os::linuxOs) == english);
    }
    // translations: the tables' own modifier names, and only the modifiers the English names (Turkish "Alt" = lower)
    CHECK (platformText ("Search (Ctrl+F)", "Suchen (Strg+F)", Os::mac) == "Suchen (" + cmd + "F)");
    CHECK (platformText ("Shift+arrows", "Umschalt+Pfeile", Os::mac) == "Umschalt+Pfeile");
    CHECK (platformText ("Low mid", "Alt orta", Os::mac) == "Alt orta");
    CHECK (platformText ("Move (snaps; Alt: free)", "Ta\xc5\x9f\xc4\xb1 (yap\xc4\xb1\xc5\x9f\xc4\xb1r; Alt: serbest)", Os::mac).find (opt + ": serbest") != std::string::npos);
    CHECK (platformText ("Copy (Ctrl+C)", "\xe3\x82\xb3\xe3\x83\x94\xe3\x83\xbc (Ctrl+C\xe3\x81\xa7)", Os::mac) == "\xe3\x82\xb3\xe3\x83\x94\xe3\x83\xbc (" + cmd + "C\xe3\x81\xa7)");
    // the chords a text names
    CHECK ((chordsIn ("Alt+Up/Down moves, Ctrl+Shift+S saves") == std::vector<lynx::keys::Chord> { { lynx::keys::up, lynx::keys::alt }, { lynx::keys::down, lynx::keys::alt },
                                                                                               { 'S', (std::uint8_t) (lynx::keys::ctrl | lynx::keys::shift) } }));
    CHECK (chordsIn ("Ctrl+click, [Ctrl+LMB], Shift+drag").empty());
}

TEST (keytext190uv_fill_keys)
{
    using namespace keytext190uv;
    CHECK (fillKeys ("Search ({0})", { "\xe2\x8c\x98" "F" }) == "Search (\xe2\x8c\x98" "F)");
    CHECK (fillKeys ("Search ({0})", { "" }) == "Search");                 // the action has no key here
    CHECK (fillKeys ("\xe6\x90\x9c\xe7\xb4\xa2\xef\xbc\x88{0}\xef\xbc\x89", { "" }) == "\xe6\x90\x9c\xe7\xb4\xa2"); // full-width brackets
    CHECK (fillKeys ("[{0}] typing piano: {1}", { "", "on" }) == "typing piano: on");
    CHECK (fillKeys ("Copied {0} notes: {1} pastes them", { "4", "" }) == "Copied 4 notes: \xe2\x80\x94 pastes them");
    CHECK (fillKeys ("On: {0} keeps stepping back. Off: {0} undoes", { "Ctrl+Z" }) == "On: Ctrl+Z keeps stepping back. Off: Ctrl+Z undoes");
}

TEST (keytext190uv_action_labels_follow_the_platform_and_the_user)
{
    using namespace keytext190uv;
    namespace k = lynx::keys;
    const k::KeyMap fl;
    const k::KeyMap onMac (mac);
    CHECK (actionLabel (fl, "browser.search", Os::windows) == "Ctrl+F");
    CHECK (actionLabel (fl, "browser.search", Os::linuxOs) == "Ctrl+F");
    CHECK (actionLabel (onMac, "browser.search", Os::mac) == "\xe2\x8c\x98" "F"); // issue #393's own text: Search (⌘F)
    // #378's moved keys: Play / pause is ⇧⌘Space on a Mac, Metronome has none
    CHECK (actionLabel (onMac, "transport.pause", Os::mac) == "\xe2\x87\xa7\xe2\x8c\x98Space");
    CHECK (actionLabel (onMac, "transport.metronome", Os::mac).empty());
    CHECK (actionLabel (fl, "transport.metronome", Os::windows) == "Ctrl+M");
    CHECK (actionLabel (onMac, "no.such.action", Os::mac).empty());
    // GNOME keeps Alt+F8: the Browser's key is Shift+Alt+F8 there
    const k::KeyMap gnome (lynx::oskeys::Platform { Os::linuxOs, lynx::oskeys::Desktop::gnome });
    CHECK (actionLabel (gnome, "panel.browser", Os::linuxOs) == "Shift+Alt+F8");
    // the user's own key
    k::KeyMap mine (mac);
    mine.setChords ("browser.search", { { 'B', (std::uint8_t) (k::ctrl | k::alt) } });
    CHECK (actionLabel (mine, "browser.search", Os::mac) == "\xe2\x8c\xa5\xe2\x8c\x98" "B");
    CHECK (lynx::keytext::fillKeys ("Search ({0})", { actionLabel (mine, "browser.search", Os::mac) }) == "Search (\xe2\x8c\xa5\xe2\x8c\x98" "B)");
    mine.setChords ("browser.search", {});
    CHECK (lynx::keytext::fillKeys ("Search ({0})", { actionLabel (mine, "browser.search", Os::mac) }) == "Search");
}

TEST (keytext190uv_every_table_shows_the_platforms_keys)
{
    // every text in use that names Ctrl (and Alt) as a key: on macOS no "Ctrl" / "Strg" (nor "Alt") is left, in English and
    // in the 14 tables; on Windows and Linux the text stays exactly as written
    using namespace keytext190uv;
    const auto used = i18ntest::sourceKeys ("src");
    std::vector<std::pair<std::string, std::map<std::string, std::string>>> tables { { "en", {} } };
    for (const auto* lang : languages)
        tables.push_back ({ lang, table (lang) });
    int checked = 0;
    for (const auto& [english, file] : used)
    {
        const auto& names = namesNotKeys();
        if (std::find (names.begin(), names.end(), english) != names.end())
            continue;
        const auto ctrl = hasWord (english, "Ctrl"), alt = hasWord (english, "Alt");
        if (! ctrl && ! alt)
            continue;
        for (const auto& [lang, t] : tables)
        {
            const auto it = t.find (english);
            const auto shown = lang == "en" ? english : (it != t.end() ? it->second : std::string());
            if (shown.empty())
                continue;
            ++checked;
            const auto onMac = platformText (english, shown, Os::mac);
            const auto bad = (ctrl && (hasWord (onMac, "Ctrl") || hasWord (onMac, "Strg"))) || (alt && hasWord (onMac, "Alt"));
            if (bad)
                std::printf ("  macOS text keeps a Windows key name (%s, %s): %s\n", lang.c_str(), file.c_str(), onMac.c_str());
            CHECK (! bad);
            CHECK (platformText (english, shown, Os::windows) == shown);
            CHECK (platformText (english, shown, Os::linuxOs) == shown);
        }
    }
    CHECK (checked > 2000); // (about 250 texts x 15 languages)
}

TEST (keytext190uv_source_scan_no_text_hard_codes_an_actions_key)
{
    // A text (tr / trc / TR_NOOP / trKeys) that names the default key of a key-map action with a modifier ("Ctrl+F", "Alt+U")
    // must take it from the key map (trKeys + ui::keytext::action): a Mac moves some (#378), and the user can rebind any.
    // Allowed: the few texts above (FL's own defaults described, keys a window reads itself, the Clip-launch layout's keys).
    using namespace keytext190uv;
    const lynx::keys::KeyMap fl;
    std::vector<std::pair<lynx::keys::Chord, std::string>> defaults;
    for (const auto& a : lynx::keys::actions())
        for (const auto& c : fl.chordsFor (a.id))
            defaults.push_back ({ c, a.id });
    int allowedSeen = 0;
    for (const auto& [english, file] : i18ntest::sourceKeys ("src"))
    {
        std::string hit;
        for (const auto& c : chordsIn (english))
            for (const auto& [d, id] : defaults)
                if (c == d && hit.empty())
                    hit = lynx::keys::toString (c) + " (" + id + ")";
        if (hit.empty())
            continue;
        bool flDefault = false;
        if (isAllowed (english, &flDefault) || isAllowedPrefix (english, &flDefault) || (isFlExtraDescription (file, english) && (flDefault = true)))
        {
            ++allowedSeen;
            // FL's default key described in words: it must stay a default key of some action on every platform, so the
            // platform's names tr() writes are that platform's real key
            if (flDefault)
                for (const auto& p : platforms190uk)
                {
                    const lynx::keys::KeyMap m (p);
                    for (const auto& c : chordsIn (english))
                    {
                        bool still = false;
                        for (const auto& a : lynx::keys::actions())
                            for (const auto& mc : m.chordsFor (a.id))
                                still = still || mc == c;
                        if (! still)
                            std::printf ("  %s: %s is no default key on %s\n", english.substr (0, 60).c_str(), lynx::keys::toString (c).c_str(), lynx::oskeys::platformName (p));
                        CHECK (still);
                    }
                }
            continue;
        }
        std::printf ("  %s names %s: use trKeys (\"... {0} ...\", { ui::keytext::action (id) }): %s\n", file.c_str(), hit.c_str(), english.substr (0, 100).c_str());
        CHECK (false);
    }
    CHECK (allowedSeen >= 20);
}

TEST (keytext190uv_source_scan_no_raw_key_text)
{
    // A text outside tr() that writes a key into a sentence (" (Ctrl+Z)", "Ctrl+drag to copy") shows "Ctrl" on a Mac. Allowed:
    // a menu's key column ("Name\tCtrl+X", a bare "Ctrl+X" for a menu row or a quick tip: ui/Theme.cpp and setQuickTip write
    // it per platform), ui::keytext::chordText's argument, the Settings search words, and the few listed below.
    using namespace keytext190uv;
    const std::pair<const char*, const char*> allowedRaw[] = {
        { "I18n.cpp", "Shift+" },                         // (the check for a text that names a Shift chord)
        { "MainComponent.cpp", " (Space; Ctrl+Space pauses)" }, // (its key replaced by the key map's, round 190uk)
        { "RackEditor.cpp", "Ctrl+" },                    // (its menu keys: "Cmd+" on a Mac)
    };
    int found = 0, scanned = 0;
    for (const auto* dir : { "src/ui", "src/core" })
        for (const auto& entry : std::filesystem::recursive_directory_iterator (dir))
        {
            const auto name = entry.path().filename().string();
            const auto ext = entry.path().extension().string();
            if (! entry.is_regular_file() || (ext != ".cpp" && ext != ".h" && ext != ".inc") || entry.path().string().find ("/i18n/") != std::string::npos
                || name == "I18nEnglish.h" || name == "KeyMap.cpp" || name == "OsKeys.cpp" || name == "KeyText.cpp" || name == "KeyText.h" || name == "ModifierMap.h")
                continue;
            std::istringstream in (i18ntest::readFile (entry.path()));
            std::string line;
            bool trOpen = false; // the previous line ended inside a tr-family call's literals
            while (std::getline (in, line))
            {
                const auto first = line.find_first_not_of (" \t");
                if (first == std::string::npos || line.compare (first, 2, "//") == 0 || line[first] == '*')
                {
                    trOpen = false;
                    continue;
                }
                bool inTr = trOpen && line[first] == '"'; // (a tr text split over lines)
                bool lastInTr = false;
                for (std::size_t pos = line.find ('"'); pos != std::string::npos; pos = line.find ('"', pos))
                {
                    if (const auto comment = line.find ("//"); comment != std::string::npos && comment < pos)
                        break;
                    std::string raw;
                    auto end = pos;
                    if (! i18ntest::quoted (line, end, raw))
                        break;
                    const auto text = i18ntest::unescape (raw);
                    auto before = line.substr (0, pos);
                    while (! before.empty() && (before.back() == ' ' || before.back() == '\t'))
                        before.pop_back();
                    // a literal right after "tr (" / "trc (" / "TR_NOOP (" / "trKeys (", or after another literal of the same call
                    const auto opens = [&before] (const char* f) {
                        const auto n = std::strlen (f);
                        return before.size() >= n && before.compare (before.size() - n, n, f) == 0
                               && (before.size() == n || ! (std::isalnum ((unsigned char) before[before.size() - n - 1]) || before[before.size() - n - 1] == '_'));
                    };
                    if (opens ("tr (") || opens ("trc (") || opens ("TR_NOOP (") || opens ("trKeys (") || opens ("tr(") || opens ("TR_NOOP("))
                        inTr = true;
                    else if (! (before.empty() || before.back() == '"') )
                        inTr = false; // (an empty start: the line continues the previous line's call; a '"' before: the same call)
                    lastInTr = inTr;
                    pos = end;
                    if (text.find ("Ctrl+") == std::string::npos && text.find ("Alt+") == std::string::npos && text.find ("Shift+") == std::string::npos)
                        continue;
                    ++scanned;
                    if (inTr || text.rfind ("\t", 0) == 0 || before.find ("chordText (") != std::string::npos || before.find ("words (") != std::string::npos)
                        continue;
                    if (const auto c = lynx::keys::parseChord (text); c.has_value() && c->isValid())
                        continue; // a bare key: a menu row's key column / a quick tip
                    bool ok = false;
                    for (const auto& [f, t] : allowedRaw)
                        ok = ok || (name == f && text == t);
                    if (! ok)
                        std::printf ("  %s writes a key into a text outside tr(): \"%s\" (use trKeys / ui::keytext)\n", name.c_str(), text.c_str());
                    CHECK (ok);
                    ++found;
                }
                const auto last = line.find_last_not_of (" \t");
                trOpen = lastInTr && last != std::string::npos && line[last] == '"';
            }
        }
    CHECK (found >= 3);       // (the allowed ones above)
    CHECK (scanned >= 30);    // (texts with a key seen at all: the scan works)
}

TEST (keytext190uv_shortcut_sheet_on_macos)
{
    using namespace keytext190uv;
    namespace k = lynx::keys;
    const k::KeyMap onMac (mac);
    const auto text = [&onMac] (const std::string& firstAction) {
        for (const auto& row : k::sheet::rows())
            if (! row.actions.empty() && row.actions.front() == firstAction)
                return k::sheet::keysText (row, onMac, Os::mac);
        return std::string ("(no row)");
    };
    CHECK (text ("view.typingPiano") == "\xe2\x8c\x98T");
    CHECK (text ("pianoRoll.selectAll") == "\xe2\x8c\x98" "A/C/X/V");
    CHECK (text ("rack.moveUp") == "\xe2\x8c\xa5\xe2\x86\x91/\xe2\x86\x93");
    // no Windows name anywhere on the sheet
    for (const auto& row : k::sheet::rows())
    {
        const auto t = k::sheet::keysText (row, onMac, Os::mac);
        CHECK (! hasWord (t, "Ctrl") && ! hasWord (t, "Alt"));
    }
}
