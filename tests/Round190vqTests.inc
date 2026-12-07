// Round 190vq: #411 FL's Piano roll Chopper (core/PianoRollTools.h chop: Group notes), #407 Clone keeps the other patterns'
// names (core/RackOps.h clonePattern, a LYNX extra on by default), #412 the "Live / Reaper style" shortcut set
// (core/KeyMap.h ShortcutSet). The windows themselves: --round190vqtest (src/Round190vqCheck.inc).
#include "core/ExtrasDefaults.h"
#include "core/KeyMap.h"
#include "core/PianoRollTools.h"
#include "core/RackOps.h"

namespace round190vq
{
// one note of a beat on key 60, and FL's Chopping\Default.fsc as LYNX reads it: four 1/16 notes on key 60
inline lynx::Pattern oneBeat (int group = 0)
{
    lynx::Pattern p;
    lynx::Note n;
    n.start = lynx::ppq; // (beat 2: Absolute pattern keeps the song's grid)
    n.length = lynx::ppq;
    n.key = 64;
    n.group = group;
    p.notes.push_back (n);
    return p;
}

inline lynx::prtools::Score flDefault()
{
    lynx::prtools::Score s;
    for (int i = 0; i < 4; ++i)
    {
        lynx::prtools::ScoreNote n;
        n.start = i * lynx::ppq / 4;
        n.length = lynx::ppq / 4;
        s.notes.push_back (n);
    }
    return s;
}

inline std::vector<std::string> names (const lynx::Song& s)
{
    std::vector<std::string> out;
    for (const auto& p : s.patterns)
        out.push_back (p.name);
    return out;
}
} // namespace round190vq

TEST (round190vq_chopper_group_notes)
{
    using namespace lynx;
    // FL's default (Group notes off): four 1/16 pieces, no group, the key moved by the pattern's key - 60
    {
        auto p = round190vq::oneBeat();
        prtools::ChopOptions o;
        CHECK (! o.groupNotes && o.absolute && o.timeMul == 4);
        prtools::chop (p, { 0 }, round190vq::flDefault(), o);
        CHECK (p.notes.size() == 4);
        for (std::size_t i = 0; i < p.notes.size(); ++i)
            CHECK (p.notes[i].start == ppq + (std::int64_t) i * ppq / 4 && p.notes[i].length == ppq / 4 && p.notes[i].group == 0 && p.notes[i].key == 64);
    }
    // Group notes on: each chopped note's pieces get one new group (the next free number), another note its own
    {
        auto p = round190vq::oneBeat();
        Note other = p.notes[0];
        other.start = 3 * ppq;
        other.key = 67;
        p.notes.push_back (other);
        Note grouped = p.notes[0]; // (an untouched note in group 5: the new groups count on from 6)
        grouped.start = 8 * ppq;
        grouped.group = 5;
        p.notes.push_back (grouped);
        prtools::ChopOptions o;
        o.groupNotes = true;
        prtools::chop (p, { 0, 1 }, round190vq::flDefault(), o);
        CHECK (p.notes.size() == 9);
        int six = 0, seven = 0, five = 0;
        for (const auto& n : p.notes)
        {
            six += n.group == 6 && n.key == 64 ? 1 : 0;
            seven += n.group == 7 && n.key == 67 ? 1 : 0;
            five += n.group == 5 ? 1 : 0;
        }
        CHECK (six == 4 && seven == 4 && five == 1);
    }
    // a note already in a group passes it on to its pieces, with Group notes on or off (FL: only group 0 gets a new one)
    for (const bool on : { false, true })
    {
        auto p = round190vq::oneBeat (3);
        prtools::ChopOptions o;
        o.groupNotes = on;
        prtools::chop (p, { 0 }, round190vq::flDefault(), o);
        CHECK (p.notes.size() == 4 && std::all_of (p.notes.begin(), p.notes.end(), [] (const Note& n) { return n.group == 3; }));
    }
    // Time mul x1/2 (wheel 3): 1/32 pieces, the hi-hat roll of the report
    {
        auto p = round190vq::oneBeat();
        prtools::ChopOptions o;
        o.timeMul = 3;
        prtools::chop (p, { 0 }, round190vq::flDefault(), o);
        CHECK (p.notes.size() == 8 && p.notes[1].start - p.notes[0].start == ppq / 8);
    }
}

TEST (round190vq_clone_keeps_names)
{
    using namespace lynx;
    const auto four = [] {
        Song s;
        s.patterns.resize (4);
        for (int i = 0; i < 4; ++i)
            s.patterns[(std::size_t) i].name = "Pattern " + std::to_string (i + 1);
        return s;
    };
    // FL (round 190ri's live check): the copy takes the next number, the default-named ones after it move down one
    auto fl = four();
    CHECK (clonePattern (fl, 2) == 3);
    CHECK ((round190vq::names (fl) == std::vector<std::string> { "Pattern 1", "Pattern 2", "Pattern 3", "Pattern 4", "Pattern 5" }));
    // issue #407's case: with the extra, no other name changes and the copy says where it came from
    auto kept = four();
    CHECK (clonePattern (kept, 2, true) == 3);
    CHECK ((round190vq::names (kept) == std::vector<std::string> { "Pattern 1", "Pattern 2", "Pattern 3", "Pattern 3 #2", "Pattern 4" }));
    CHECK (clonePattern (kept, 2, true) == 3 && kept.patterns[3].name == "Pattern 3 #3" && kept.patterns[5].name == "Pattern 4");
    // a named pattern: the same either way
    auto named = four();
    named.patterns[0].name = "Drop";
    clonePattern (named, 0, true);
    CHECK (named.patterns[1].name == "Drop #2" && named.patterns[2].name == "Pattern 2");
    // the extra: listed, on by default (the owner's brief), off with the page's "FL-exact"
    CHECK (extras::defaultOn ("patterns.cloneKeepsNames") && ! extras::flExactOn ("patterns.cloneKeepsNames") && patternclone::keepNames());
}

TEST (round190vq_shortcut_set)
{
    using namespace lynx::keys;
    const Chord ctrlD { 'D', ctrl }, ctrlB { 'B', ctrl }, ctrlShiftA { 'A', (std::uint8_t) (ctrl | shift) };
    KeyMap map (lynx::oskeys::Platform::flReference());
    CHECK (map.shortcutSet() == ShortcutSet::fl);
    CHECK (map.find (ctrlD, Context::pianoRoll, false) == "pianoRoll.deselect" && map.find (ctrlB, Context::pianoRoll, false) == "pianoRoll.duplicate");
    const auto before = map.conflicts().size();

    map.setShortcutSet (ShortcutSet::liveReaper);
    for (const auto* panel : { "pianoRoll.", "playlist." })
    {
        const auto context = std::string (panel) == "pianoRoll." ? Context::pianoRoll : Context::playlist;
        CHECK (map.find (ctrlD, context, false) == std::string (panel) + "duplicate");
        CHECK (map.find (ctrlB, context, false) == std::string (panel) + "duplicate"); // (Ctrl+B still works)
        CHECK (map.find (ctrlShiftA, context, false) == std::string (panel) + "deselect");
        CHECK (map.chordsFor (std::string (panel) + "duplicate").front() == ctrlD); // (the menus and the F1 sheet show Ctrl+D)
        CHECK (map.isDefault (std::string (panel) + "duplicate") && map.isDefault (std::string (panel) + "deselect"));
    }
    CHECK (map.conflicts().size() == before); // no new clash
    CHECK (map.overridesJson().find ("duplicate") == std::string::npos); // (the set's defaults are not written as overrides)
    // the F1 sheet's row follows the map
    for (const auto& row : sheet::rows())
        if (! row.actions.empty() && row.actions.front() == "pianoRoll.duplicate")
            CHECK (sheet::keysText (row, map, lynx::modmap::Os::windows).find ("Ctrl+D") != std::string::npos);

    // the user's own keys stay on top of either set
    map.setShortcutSet (ShortcutSet::fl);
    const Chord own { 'Q', (std::uint8_t) (ctrl | alt) };
    map.setChords ("pianoRoll.deselect", { own });
    map.setShortcutSet (ShortcutSet::liveReaper);
    CHECK (map.chordsFor ("pianoRoll.deselect") == std::vector<Chord> { own });
    CHECK (map.find (ctrlD, Context::pianoRoll, false) == "pianoRoll.duplicate");
    map.setShortcutSet (ShortcutSet::fl);
    CHECK (map.chordsFor ("pianoRoll.deselect") == std::vector<Chord> { own });
    CHECK (map.chordsFor ("pianoRoll.duplicate") == std::vector<Chord> { ctrlB } && map.chordsFor ("playlist.deselect") == std::vector<Chord> { ctrlD });
    // a reload: keys.json read over FL's set, then the saved set applied (MainComponent::loadKeyMap's order)
    map.setShortcutSet (ShortcutSet::liveReaper);
    const auto json = map.overridesJson();
    KeyMap again (lynx::oskeys::Platform::flReference());
    CHECK (again.loadJson (json));
    again.setShortcutSet (ShortcutSet::liveReaper);
    CHECK (again.chordsFor ("pianoRoll.deselect") == map.chordsFor ("pianoRoll.deselect") && again.chordsFor ("playlist.duplicate") == map.chordsFor ("playlist.duplicate")
           && again.chordsFor ("playlist.deselect") == std::vector<Chord> { ctrlShiftA });
    CHECK (shortcutSetFromId (shortcutSetId (ShortcutSet::liveReaper)) == ShortcutSet::liveReaper && shortcutSetFromId ("x") == ShortcutSet::fl);
}
