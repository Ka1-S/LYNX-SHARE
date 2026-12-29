// Round 194t (0.1.36): the JUCE-free parts of the fixes the real-use sweep asked for.

#include "core/PatternRename.h"
#include "core/StepText.h"
#include "core/ContextKey.h"

// --- #563 / #557: renaming a pattern renames the track that holds only its clips, unless the user named that track
TEST (round194t_pattern_rename_follows_to_its_track)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.playlist.clear();
    s.patterns.resize (2);
    s.patterns[0].name = "Pattern 1";
    s.patterns[1].name = "Pattern 2";
    s.playlistTracks.assign (5, {});
    const auto clip = [&s] (int pattern, int track) {
        Clip c;
        c.kind = ClipKind::pattern;
        c.pattern = pattern;
        c.track = track;
        c.length = 4 * ppq;
        s.playlist.push_back (c);
    };
    clip (0, 0);                              // track 1: only Pattern 1, no name (default)
    clip (0, 1);                              // track 2: Pattern 1, named "Track 2" (the default spelled out)
    clip (0, 2); clip (1, 2);                 // track 3: both patterns: not that pattern's track
    clip (0, 3); s.playlistTracks[3].name = "Drums"; // track 4: a name the user typed
    patternrename::renamesTrack() = true;
    CHECK (patternrename::rename (s, 0, "Bass") == 2);
    CHECK (s.patterns[0].name == "Bass");
    CHECK (s.playlistTracks[0].name == "Bass");
    CHECK (s.playlistTracks[1].name == "Bass");
    CHECK (s.playlistTracks[2].name.empty());
    CHECK (s.playlistTracks[3].name == "Drums");
    // renamed again: the tracks carry the pattern's old name, so they follow
    CHECK (patternrename::rename (s, 0, "Sub bass") == 2);
    CHECK (s.playlistTracks[0].name == "Sub bass" && s.playlistTracks[1].name == "Sub bass");
    // the same name, or an empty one: nothing else changes
    CHECK (patternrename::rename (s, 0, "Sub bass") == 0);
    // the extra off: FL's way, only the pattern
    patternrename::renamesTrack() = false;
    CHECK (patternrename::rename (s, 0, "Low") == 0);
    CHECK (s.patterns[0].name == "Low" && s.playlistTracks[0].name == "Sub bass");
    patternrename::renamesTrack() = true;
    // a pattern no track holds alone
    CHECK (patternrename::rename (s, 1, "Lead") == 0);
    CHECK (patternrename::rename (s, 7, "Nothing") == 0);
}

// --- QUEUE-0.1.37 Q98: the crash notice's last step, split into a translatable start and the name it carries
TEST (round194t_crash_step_is_split_for_translation)
{
    using namespace lynx;
    auto p = steptext::split ("loaded plugin Serum 2");
    CHECK (p.format != nullptr && std::string (p.format) == "loaded the plugin {0}" && p.name == "Serum 2");
    p = steptext::split ("opening project without plugins Song.lynx");
    CHECK (p.format != nullptr && std::string (p.format) == "opening the project {0} without plugins" && p.name == "Song.lynx");
    p = steptext::split ("opening project Song.lynx");
    CHECK (p.format != nullptr && std::string (p.format) == "opening the project {0}" && p.name == "Song.lynx");
    p = steptext::split ("closing");
    CHECK (p.format != nullptr && p.name.empty());
    CHECK (steptext::split ("closing the editor of ").format == nullptr); // (no name: as written)
    CHECK (steptext::split ("something new").format == nullptr);
}

// --- Q46b follow-up (192d's read): only LYNX's own "@context: " keys lose their context; a name from outside shows as written
TEST (round194t_context_strip_never_touches_outside_names)
{
    using namespace lynx;
    const auto own = [] (std::string_view k) { return k == "@gain: Trim" || k == "@color: Red"; };
    CHECK (contextkey::shownUntranslated ("@gain: Trim", own) == "Trim");
    CHECK (contextkey::shownUntranslated ("@color: Red", own) == "Red");
    CHECK (contextkey::shownUntranslated ("@home: mix", own) == "@home: mix");        // a user's track or preset name
    CHECK (contextkey::shownUntranslated ("@gain: Trim v2", own) == "@gain: Trim v2"); // not the key itself
    CHECK (contextkey::shownUntranslated ("@nocolon", own) == "@nocolon");
    CHECK (contextkey::shownUntranslated ("Trim", own) == "Trim");
    CHECK (contextkey::shownUntranslated ("", own).empty());
    CHECK (contextkey::shownUntranslated ("@gain: Trim", nullptr) == "@gain: Trim");   // nobody to ask: as written
}

// --- Q46b follow-up: the list of our own "@" keys comes from the compiled-in reference table (ui/I18nData.h), so an
// installed LYNX without a resources folder still knows them
TEST (round194t_own_context_keys_are_compiled_in)
{
    const lynx::i18n::data::Table* ref = nullptr;
    for (const auto& t : lynx::i18n::data::tables)
        if (std::string (t.id) == "pt-BR")
            ref = &t;
    CHECK (ref != nullptr);
    if (ref == nullptr)
        return;
    const auto text = lynx::inflateZlib (ref->zlib, ref->zlibSize, false, ref->textSize + 16);
    CHECK (text && text->size() == ref->textSize);
    if (! text)
        return;
    const std::string table ((const char*) text->data(), text->size());
    CHECK (table.find ("\n\"@gain: Trim\" = ") != std::string::npos);
    CHECK (table.find ("\"@home: mix\"") == std::string::npos);
    // (192d's read) every own "@" key, as tr() is handed it, loses its "@context: " in English: none keeps an "@"
    const auto own = lynx::contextkey::ownKeysFromTable (table);
    CHECK (own.size() > 100);
    const auto isOwn = [&own] (std::string_view k) { return own.count (std::string (k)) > 0; };
    int kept = 0;
    for (const auto& k : own)
        if (k.find (": ") != std::string::npos && ! lynx::contextkey::shownUntranslated (k, isOwn).empty()
            && lynx::contextkey::shownUntranslated (k, isOwn).front() == '@')
            ++kept;
    CHECK (kept == 0);
    // an escaped key matches its raw form
    const auto escaped = lynx::contextkey::ownKeysFromTable ("\"@q: say \\\"hi\\\"\\nthere\" = \"x\"\n\"plain\" = \"y\"\n");
    CHECK (escaped.size() == 1 && escaped.count ("@q: say \"hi\"\nthere") == 1);
}

// --- #573 (192d's read): the Playlist's Ctrl+L action has its own name in Manage shortcuts, so the two "Pattern / song mode"
// rows can be told apart
TEST (round194t_playlist_toggle_mode_has_its_own_label)
{
    using namespace lynx::keys;
    const auto* global = findAction ("transport.toggleMode");
    const auto* playlist = findAction ("playlist.toggleMode");
    CHECK (global != nullptr && playlist != nullptr);
    if (global == nullptr || playlist == nullptr)
        return;
    CHECK (std::string (global->description) == "Pattern / song mode");
    CHECK (std::string (playlist->description) == "Pattern / song mode (Playlist)");
    CHECK (playlist->context == Context::playlist);
    KeyMap map;
    CHECK (map.find ({ 'L', ctrl }, Context::playlist, false) == "playlist.toggleMode");
    CHECK (map.find ({ 'L', ctrl }, Context::global, true).empty());
}
