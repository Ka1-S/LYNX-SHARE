// Round 190tb (0.1.33 details pass): FL 2026's hint-bar readouts and the arrow keys, from the round's live captures
// (/mnt/e/lynx-work/details033_190tb/s/CAPTURES.md, docs/analise/DETAILS-0.1.33.md).

#include "core/ArrowKeys.h"
#include "core/ExtrasDefaults.h"
#include "core/KeyMap.h"
#include "core/LynxExtras.h"
#include "core/HoverReadout.h"

// The readouts FL writes in its hint bar (captures A1, B1): bar : step : tick at FL's 96 PPQ, a length in bars : steps :
// ticks, the ruler's time as m'ss'', a key as "name / number".
TEST (details190tb_readouts)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.beatsPerBar = 4;
    song.beatUnit = 4;
    const auto bar = (double) song.meter().bar();
    // pattern time: from bar 1
    CHECK (readout::position (song, 0.0, false) == "1:01:00");
    CHECK (readout::position (song, bar + 2 * ticksPerStep + ticksPerStep / 2, false) == "2:03:12");
    CHECK (readout::position (song, 33 * bar + 2 * ticksPerStep + 18 * ticksPerStep / 24, false) == "34:03:18"); // (capture A1a)
    CHECK (readout::position (song, -5.0, false) == "1:01:00");
    // song time without time signature markers: the same
    CHECK (readout::position (song, 13 * bar + 15 * ticksPerStep + 23 * ticksPerStep / 24, true) == "14:16:23"); // (capture A1j)
    // lengths: "4:00:00" a four-bar clip, "1:00:00" a bar-long note, "134:08:01" (capture A1f)
    CHECK (readout::length (song, 4 * bar) == "4:00:00");
    CHECK (readout::length (song, bar) == "1:00:00");
    CHECK (readout::length (song, 134 * bar + 8 * ticksPerStep + ticksPerStep / 24) == "134:08:01");
    CHECK (readout::length (song, 0.0) == "0:00:00");
    // the ruler's clock and a key
    CHECK (readout::clock (22.7) == "0'22''");
    CHECK (readout::clock (65.0) == "1'05''");
    CHECK (readout::clock (-1.0) == "0'00''");
    CHECK (readout::key ("B3", 47) == "B3 / 47");
}

// FL 2026's arrows (captures A9x / B3x): alone they scroll the Piano roll and the Playlist; Shift+arrows move the selection,
// Ctrl+Up / Down an octave. The plain arrows are actions of their own; the LYNX extra brings back their old move.
TEST (details190tb_arrow_keys)
{
    using namespace lynx;
    using namespace lynx::keys;
    const KeyMap map;
    CHECK (map.find ({ up, none }, Context::pianoRoll, true) == "pianoRoll.arrowUp");
    CHECK (map.find ({ down, none }, Context::pianoRoll, true) == "pianoRoll.arrowDown");
    CHECK (map.find ({ left, none }, Context::pianoRoll, true) == "pianoRoll.arrowLeft");
    CHECK (map.find ({ right, none }, Context::pianoRoll, true) == "pianoRoll.arrowRight");
    CHECK (map.find ({ up, shift }, Context::pianoRoll, false) == "pianoRoll.transposeUp");
    CHECK (map.find ({ down, shift }, Context::pianoRoll, false) == "pianoRoll.transposeDown");
    CHECK (map.find ({ left, shift }, Context::pianoRoll, false) == "pianoRoll.shiftLeft");
    CHECK (map.find ({ up, ctrl }, Context::pianoRoll, false) == "pianoRoll.octaveUp");
    CHECK (map.find ({ up, none }, Context::playlist, true) == "playlist.arrowUp");
    CHECK (map.find ({ down, none }, Context::playlist, true) == "playlist.arrowDown");
    CHECK (map.find ({ up, shift }, Context::playlist, false) == "playlist.shiftUp");
    // the rule: the Pattern layout scrolls (FL); the other layouts and the extra move the selection
    const auto was = arrowkeys::plainMoves();
    arrowkeys::setPlainMoves (false);
    CHECK (arrowkeys::plainScrolls (true) && ! arrowkeys::plainScrolls (false));
    arrowkeys::setPlainMoves (true);
    CHECK (! arrowkeys::plainScrolls (true) && ! arrowkeys::plainScrolls (false));
    arrowkeys::setPlainMoves (was);
    // the extra is listed, off by default (it changes what FL's keys do)
    bool listed = false;
    for (const auto& item : extras::items)
        if (std::string_view (item.id) == "editing.plainArrowsMove")
            listed = std::string_view (item.settingsKey) == "ui-options.txt:plainArrowsMove";
    CHECK (listed && ! extras::defaultOn ("editing.plainArrowsMove"));
}
