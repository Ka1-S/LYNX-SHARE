// Round 190td (QUEUE 0.1.33 items 72-78, owner decisions D1 / D2): undo names per layout, the Esc switch, a restored
// selection over undo. Engine-level checks are in the --selftest item "details190td" (src/Details190tdCheck.inc).

#include <set>

#include "core/EscClose.h"
#include "core/ExportOptions.h"
#include "core/ExtrasDefaults.h"
#include "core/History.h"
#include "core/LayoutStyle.h"
#include "core/LynxExtras.h"
#include "core/SelectionKeep.h"
#include "core/UndoNames.h"
#include "core/ValueMath.h"

namespace
{
lynx::Song details190tdSong()
{
    auto song = lynx::Song::makeDefault();
    song.patterns[0].name = "Synth Bass";
    song.patterns[0].notes.clear();
    for (int i = 0; i < 4; ++i)
    {
        lynx::Note n;
        n.start = i * 384;
        n.length = 384;
        n.key = 47 + i;
        song.patterns[0].notes.push_back (n);
    }
    return song;
}

std::string flName190td (const lynx::ChangeLabel& l) { return lynx::undonames::inLayout (l.action, l.actionArg, lynx::layoutstyle::Style::pattern, false); }
std::string liveName190td (const lynx::ChangeLabel& l) { return lynx::undonames::inLayout (l.action, l.actionArg, lynx::layoutstyle::Style::clipLaunch, false); }
} // namespace

TEST (details190td_every_action_has_fl_and_live_names)
{
    using namespace lynx::undonames;
    std::set<std::string> seen;
    for (int a = 1; a < (int) Action::count; ++a)
    {
        const auto n = names ((Action) a);
        CHECK (n.fl != nullptr && std::string (n.fl).size() > 2);
        // FL's Edit menu shows its names in lowercase (captures 190tb A2, B7, C2...): only the {0} argument may hold capitals
        auto text = std::string (n.fl);
        if (const auto at = text.find ("({0}"); at != std::string::npos) text = text.substr (0, at);
        for (const auto c : text) CHECK (! (c >= 'A' && c <= 'Z') || text.find ("(") != std::string::npos);
        if ((Action) a != Action::start)
            CHECK (n.live != nullptr && n.live[0] >= 'A' && n.live[0] <= 'Z'); // (Live capitalises: "Drop Clip(s)")
    }
    // the captured ones, verbatim
    CHECK (std::string (names (Action::clipMove).fl) == "playlist move clip");
    CHECK (std::string (names (Action::clipMove).live) == "Drop Clip(s)");
    CHECK (std::string (names (Action::clipDelete).fl) == "playlist delete clip");
    CHECK (std::string (names (Action::clipDelete).live) == "Delete Clip(s)");
    CHECK (std::string (names (Action::noteAdd).fl) == "piano roll add note");
    CHECK (std::string (names (Action::trackName).fl) == "name/color/icon playlist track(s)");
    CHECK (std::string (names (Action::insertVolume).live) == "Change \"Track Volume\"");
    CHECK (std::string (names (Action::stepEdit).fl) == "step seq edit");
    CHECK (std::string (names (Action::tempo).fl) == "knob tweak (Tempo)");
    // the forms: lowercase in a menu, capitalised in a list (FL's History: "Playlist move clip"), Live's as is
    CHECK (inLayout (Action::clipMove, {}, lynx::layoutstyle::Style::pattern, false) == "playlist move clip");
    CHECK (inLayout (Action::clipMove, {}, lynx::layoutstyle::Style::pattern, true) == "Playlist move clip");
    CHECK (inLayout (Action::clipMove, {}, lynx::layoutstyle::Style::clipLaunch, true) == "Drop Clip(s)");
    CHECK (inLayout (Action::clipMove, {}, lynx::layoutstyle::Style::simple, true).empty()); // (LYNX's own, translated)
    CHECK (inLayout (Action::none, {}, lynx::layoutstyle::Style::pattern, true).empty());
    CHECK (inLayout (Action::insertVolume, "KICK", lynx::layoutstyle::Style::pattern, false) == "knob tweak (KICK - Volume)");
    CHECK (inLayout (Action::start, {}, lynx::layoutstyle::Style::pattern, true) == "Last reset");
    CHECK (inLayout (Action::start, {}, lynx::layoutstyle::Style::clipLaunch, true).empty());
}

TEST (details190td_note_edits_are_named_by_what_changed)
{
    using namespace lynx;
    using undonames::Action;
    const auto before = details190tdSong();
    auto added = before;
    added.patterns[0].notes.push_back ({});
    CHECK (describeChange (before, added).action == Action::noteAdd);
    CHECK (std::string (describeChange (before, added).text) == "Add notes: {0}"); // (LYNX's name unchanged: Simple)
    CHECK (flName190td (describeChange (before, added)) == "piano roll add note");
    CHECK (describeChange (added, before).action == Action::noteDelete);
    auto moved = before;
    moved.patterns[0].notes[1].start += 10;
    CHECK (describeChange (before, moved).action == Action::noteMove);
    auto transposed = before;
    transposed.patterns[0].notes[2].key += 1;
    CHECK (describeChange (before, transposed).action == Action::noteMove); // (a mouse drag up; the keys name "transpose")
    auto resized = before;
    resized.patterns[0].notes[0].length += 96;
    CHECK (describeChange (before, resized).action == Action::noteResize);
    auto leftEdge = before; // a start moved with its end kept: the left edge
    leftEdge.patterns[0].notes[3].start += 96;
    leftEdge.patterns[0].notes[3].length -= 96;
    CHECK (describeChange (before, leftEdge).action == Action::noteResize);
    auto velocity = before;
    velocity.patterns[0].notes[0].velocity = 0.3f;
    CHECK (flName190td (describeChange (before, velocity)) == "velocity edit");
    auto muted = before;
    muted.patterns[0].notes[0].muted = true;
    CHECK (describeChange (before, muted).action == Action::noteMute);
    auto pan = before;
    pan.patterns[0].notes[0].pan = 0.5f;
    CHECK (describeChange (before, pan).action == Action::noteProperties);
    // a move that re-sorted the notes is still a move
    auto sorted = before;
    std::swap (sorted.patterns[0].notes[0], sorted.patterns[0].notes[1]);
    sorted.patterns[0].notes[0].start = 0;
    sorted.patterns[0].notes[1].start = 384;
    sorted.patterns[0].notes[0].key = 48; // (the one that went first)
    CHECK (describeChange (before, sorted).action == Action::noteMove);
}

TEST (details190td_clip_edits_are_named_by_what_changed)
{
    using namespace lynx;
    using undonames::Action;
    auto before = details190tdSong();
    before.playlist.edit().clear();
    for (int i = 0; i < 2; ++i)
    {
        Clip c;
        c.pattern = 0;
        c.track = i;
        c.start = 0;
        c.length = 4 * 384;
        before.playlist.edit().push_back (c);
    }
    auto added = before;
    auto extra = before.playlist[0];
    extra.start = 8 * 384;
    added.playlist.edit().push_back (extra);
    CHECK (flName190td (describeChange (before, added)) == "playlist add clip");
    CHECK (liveName190td (describeChange (added, before)) == "Delete Clip(s)");
    auto moved = before;
    moved.playlist.edit()[0].start += 96;
    CHECK (flName190td (describeChange (before, moved)) == "playlist move clip");
    CHECK (liveName190td (describeChange (before, moved)) == "Drop Clip(s)");
    auto resized = before;
    resized.playlist.edit()[1].length -= 96;
    CHECK (describeChange (before, resized).action == Action::clipResize);
    auto muted = before;
    muted.playlist.edit()[0].muted = true;
    CHECK (flName190td (describeChange (before, muted)) == "mute/unmute clip");
    auto sliced = before; // one clip cut in two
    sliced.playlist.edit()[0].length = 2 * 384;
    auto second = before.playlist[0];
    second.start = 2 * 384;
    second.length = 2 * 384;
    sliced.playlist.edit().push_back (second);
    CHECK (describeChange (before, sliced).action == Action::clipSlice);
    CHECK (std::string (describeChange (before, sliced).text) == "Add clips"); // (LYNX's name unchanged)
}

TEST (details190td_rack_mixer_song_edits_are_named)
{
    using namespace lynx;
    using undonames::Action;
    const auto before = details190tdSong();
    auto tempo = before;
    tempo.bpm += 1.0;
    CHECK (flName190td (describeChange (before, tempo)) == "knob tweak (Tempo)");
    CHECK (std::string (describeChange (before, tempo).text) == "Tempo");
    if (! before.channels.empty())
    {
        auto renamed = before;
        renamed.channels[0].name = "x";
        CHECK (flName190td (describeChange (before, renamed)) == "name/color/icon channel(s)");
        auto panned = before;
        panned.channels[0].pan = 0.25f;
        CHECK (flName190td (describeChange (before, panned)) == "knob tweak (Channel panning)");
        auto muted = before;
        muted.channels[0].muted = ! muted.channels[0].muted;
        CHECK (flName190td (describeChange (before, muted)) == "knob tweak (Mute / solo)");
    }
    if (before.mixer.size() > 1)
    {
        auto louder = before;
        louder.mixer[1].volume *= 0.5f;
        louder.mixer[1].name = before.mixer[1].name;
        const auto l = describeChange (before, louder);
        CHECK (l.action == Action::insertVolume);
        CHECK (flName190td (l) == "knob tweak (" + before.mixer[1].name + " - Volume)");
        CHECK (liveName190td (l) == "Change \"Track Volume\"");
    }
    auto marker = before;
    marker.addMarker ({ 384, "Marker #1" });
    CHECK (flName190td (describeChange (before, marker)) == "playlist add marker");
}

TEST (details190td_d1_esc_clears_the_selection_first)
{
    using namespace lynx;
    CHECK (escclose::clearsSelectionFirst()); // on by default (LYNX's #217)
    CHECK (extras::defaultOn ("general.escClearsSelection"));
    CHECK (! extras::flExactOn ("general.escClearsSelection")); // (the page's FL-exact button turns it off)
    bool listed = false;
    for (const auto& item : extras::items)
        if (item.id == "general.escClearsSelection")
            listed = item.settingsKey == "ui-options.txt:escClearsSelection";
    CHECK (listed);
    // on: a selection is cleared first
    CHECK (escclose::clearsSelection (true, true, true, true));
    // off, FL-exact: the Pattern layout's Esc closes the window and keeps the selection
    CHECK (! escclose::clearsSelection (true, false, true, true));
    // off, but nothing closes there (Clip-launch / Simple, or Esc closes nothing): the selection is still cleared
    CHECK (escclose::clearsSelection (true, false, true, false));
    CHECK (escclose::clearsSelection (true, false, false, true));
    // no selection: nothing to clear either way
    CHECK (! escclose::clearsSelection (false, true, true, true));
}

TEST (details190td_75_undo_reselects_what_it_brought_back)
{
    using lynx::selkeep::remap;
    const std::vector<int> before { 1, 2, 4 };   // clip 3 deleted (nothing selected after the Del)
    const std::vector<int> after { 1, 2, 3, 4 }; // undo: it is back
    CHECK (remap (before, {}, after).empty());              // (the old rule: only what was selected)
    CHECK (remap (before, {}, after, true) == std::vector<int> { 2 }); // FL 2026 (A8.2): the restored clip selected
    CHECK (remap (before, { 0 }, after, true) == (std::vector<int> { 0, 2 }));
    // a move undone (as many gone as appeared): the pairing rule, unchanged
    CHECK (remap (std::vector<int> { 1, 5 }, { 1 }, std::vector<int> { 1, 2 }, true) == std::vector<int> { 1 });
    // a redo of the delete: nothing comes back, nothing new is selected
    CHECK (remap (after, {}, before, true).empty());
}

TEST (details190td_77_fl_wheel_steps_per_modifier)
{
    using namespace lynx::controls;
    // Fruity Soft Clipper's POST at 50 % (capture 190td F3): plain 5 %, Ctrl 2.5 %, Shift 10 %, Alt to the end
    const auto knob = [] (double v, double n, WheelMods m) { return flWheelValue (v, n, 0.0, 1.0, std::nullopt, 0.05, 0.5, m); };
    CHECK (std::abs (knob (0.5, 1, WheelMods::plain) - 0.55) < 1e-9);
    CHECK (std::abs (knob (0.5, -1, WheelMods::plain) - 0.45) < 1e-9);
    CHECK (std::abs (knob (0.5, 1, WheelMods::fine) - 0.525) < 1e-9);
    CHECK (std::abs (knob (0.5, 1, WheelMods::coarse) - 0.60) < 1e-9);
    CHECK (knob (0.5, 1, WheelMods::jump) == 1.0);  // (a knob's default is no stop: capture 190td F3, the 78 % volume)
    CHECK (knob (1.0, 1, WheelMods::jump) == 1.0);  // (at the end: stays)
    CHECK (knob (0.5, -1, WheelMods::jump) == 0.0); // down: the minimum
    CHECK (knob (1.0, 1, WheelMods::plain) == 1.0); // (clamped)
    // the KICK fader (0-125 %, 0 dB = 100 %): 1 % a notch, Shift 2 %, Alt 44 % -> 100 % -> 125 %, down 107 % -> 100 % -> 0 %
    const auto fader = [] (double v, double n, WheelMods m) { return flWheelValue (v, n, 0.0, 1.0, 0.8, 1.0 / 125.0, 1.0 / 3.0, m); };
    // the channel volume knob (0-100 %): 3 % a notch, Ctrl 2 %, Shift 6 %
    const auto channel = [] (double v, double n, WheelMods m) { return flWheelValue (v, n, 0.0, 1.0, std::nullopt, 0.03, 2.0 / 3.0, m); };
    CHECK (std::abs (channel (0.47, 1, WheelMods::plain) - 0.50) < 1e-9);
    CHECK (std::abs (channel (0.50, 1, WheelMods::fine) - 0.52) < 1e-9);
    CHECK (std::abs (channel (0.52, 1, WheelMods::coarse) - 0.58) < 1e-9);
    CHECK (channel (1.0, -1, WheelMods::jump) == 0.0); // (skips the 78 % default)
    CHECK (std::abs (fader (0.44 / 1.25, 1, WheelMods::plain) * 125.0 - 45.0) < 1e-6);
    CHECK (std::abs (fader (0.44 / 1.25, 1, WheelMods::coarse) * 125.0 - 46.0) < 1e-6);
    CHECK (fader (0.44 / 1.25, 1, WheelMods::jump) == 0.8);
    CHECK (fader (0.8, 1, WheelMods::jump) == 1.0);
    CHECK (fader (1.07 / 1.25, -1, WheelMods::jump) == 0.8);
    CHECK (fader (0.8, -1, WheelMods::jump) == 0.0);
    // the modifiers
    CHECK (flWheelMods (false, false, false) == WheelMods::plain);
    CHECK (flWheelMods (true, false, false) == WheelMods::fine);
    CHECK (flWheelMods (false, true, false) == WheelMods::coarse);
    CHECK (flWheelMods (true, true, false) == WheelMods::ultraFine); // (LYNX's own, kept)
    CHECK (flWheelMods (true, true, true) == WheelMods::jump);
    // FL's tempo (capture 190tb C4): 1 BPM, Shift 2, the decimals 0.001
    CHECK (flTempoWheelStep (1.0, false) == 1.0); // (round 190tv: the unit of the digit under the pointer)
    CHECK (flTempoWheelStep (1.0, true) == 2.0);
    CHECK (flTempoWheelStep (0.001, false) == 0.001);
}

TEST (details190td_355_export_preset_rename)
{
    using namespace lynx::exportopts;
    Options a, b;
    b.format = Format::mp3;
    auto list = withPreset (withPreset ({}, { "Stems for mixing", a }), { "MP3 demo", b });
    auto renamed = withPresetRenamed (list, "stems for MIXING", "  Stems (final) ");
    CHECK (renamed.size() == 2);
    CHECK (std::any_of (renamed.begin(), renamed.end(), [&] (const Preset& p) { return p.name == "Stems (final)" && p.options == a; }));
    CHECK (std::none_of (renamed.begin(), renamed.end(), [] (const Preset& p) { return p.name == "Stems for mixing"; }));
    CHECK (withPresetRenamed (list, "missing", "x") == list); // (nothing to rename)
    CHECK (withPresetRenamed (list, "MP3 demo", "   ") == list); // (no name)
    // onto another preset's name: that one is replaced, as Save as replaces it
    const auto onto = withPresetRenamed (list, "MP3 demo", "Stems for mixing");
    CHECK (onto.size() == 1 && onto.front().options == b);
}
