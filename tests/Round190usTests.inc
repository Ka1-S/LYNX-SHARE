// --- Round 190us: issue #388, the Interface font list's rows in their own faces (core/FontPreview.h); queue item 134, the
// Clip-launch layout plays on past the song's end (core/SongWrap.h playsOnPastEnd) and hosted plugins are told the
// transport live playback runs (core/Scheduler.h HostRun). The window side is --round190ustest (src/Round190usCheck.inc).

#include "core/FontPreview.h"
#include "core/Scheduler.h"
#include "core/SongWrap.h"

TEST (round190us_a_face_shows_its_own_name_unless_it_cannot)
{
    using namespace lynx;
    using Glyph = std::optional<std::uint32_t>;
    const auto text = [] (char32_t c) -> Glyph { return c < 0xE000 ? Glyph ((std::uint32_t) c + 3) : std::nullopt; }; // (no private-use glyphs)
    const auto symbol = [] (char32_t c) -> Glyph {
        if (c >= 0xF020 && c <= 0xF0FF)
            return (std::uint32_t) (c - 0xF000 + 3);
        return c >= 0x20 && c <= 0xFF ? Glyph ((std::uint32_t) c + 3) : std::nullopt; // (the shaper's symbol mapping)
    };
    const auto notdef = [] (char32_t c) -> Glyph { return c == U'q' ? Glyph (0u) : Glyph ((std::uint32_t) c); };
    const auto nerd = [] (char32_t c) -> Glyph { return (std::uint32_t) c + 7; };
    CHECK (fontpreview::showsOwnName (U"Ubuntu Sans", text));
    CHECK (fontpreview::showsOwnName (U"微软雅黑", text)); // (a localized name: its own characters)
    CHECK (! fontpreview::showsOwnName (U"Wingdings 3", symbol));
    CHECK (! fontpreview::showsOwnName (U"Noto Sans Syriac", [] (char32_t c) -> Glyph { return c >= 0x0700 ? Glyph (5u) : std::nullopt; }));
    CHECK (fontpreview::showsOwnName (U"Box", notdef));   // (every letter has a glyph)
    CHECK (! fontpreview::showsOwnName (U"Quq", notdef)); // ('q' maps to .notdef)
    CHECK (fontpreview::showsOwnName (U"Hack Nerd Font", nerd));
    CHECK (! fontpreview::showsOwnName (U"", text));
}

TEST (round190us_the_face_cache_drops_the_least_recently_drawn)
{
    lynx::fontpreview::Lru<int> lru (3);
    lru.put ("a", 1);
    lru.put ("b", 2);
    lru.put ("c", 3);
    CHECK (lru.find ("a") != nullptr); // a drawn again
    lru.put ("d", 4);                  // b goes
    CHECK (lru.size() == 3);
    CHECK (lru.find ("b") == nullptr);
    CHECK (lru.find ("a") != nullptr && *lru.find ("a") == 1);
    lru.put ("a", 7);
    CHECK (lru.size() == 3 && *lru.find ("a") == 7);
    lru.clear();
    CHECK (lru.size() == 0 && lru.find ("c") == nullptr);
}

TEST (round190us_clip_launch_plays_on_past_the_song_end)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.mode = PlayMode::song;
    CHECK (songwrap::playsOnPastEnd (s, true));
    CHECK (! songwrap::playsOnPastEnd (s, false)); // Pattern / Simple: FL's loop at the end
    s.loopStart = 0;
    s.loopEnd = s.barTicks();
    CHECK (! songwrap::playsOnPastEnd (s, true)); // the loop region loops
    s.loopOff = true;
    CHECK (songwrap::playsOnPastEnd (s, true)); // the range kept, its loop off
    s.performanceMode = true;
    CHECK (! songwrap::playsOnPastEnd (s, true)); // FL's Performance mode loops back to its Start marker
    s.performanceMode = false;
    s.mode = PlayMode::pattern;
    CHECK (! songwrap::playsOnPastEnd (s, true));
}

TEST (round190us_plugins_see_the_transport_that_plays)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.mode = PlayMode::song;
    const auto bar = s.barTicks();
    const auto songLength = 2 * bar;
    const auto tick = 5.0 * (double) bar; // past the song's end
    // an export (no HostRun): as it always was
    CHECK (hostPositionTick (s, tick, songLength) == std::fmod (tick, (double) songLength));
    CHECK (hostPositionWrap (s, songLength).at == (double) songLength);
    HostRun live;
    live.live = true;
    CHECK (hostPositionTick (s, tick, songLength, live) == std::fmod (tick, (double) songLength)); // live, wrapping: the same
    live.runsOn = true; // Clip-launch past the end, an empty song, a linear recording
    CHECK (hostPositionTick (s, tick, songLength, live) == tick);
    CHECK (hostPositionWrap (s, songLength, live).at == 0.0);
    CHECK (! hostLooping (s, live));
    // a loop range with the switch off: live wraps at the song's end and says so; an export keeps its old view
    s.loopStart = 0;
    s.loopEnd = bar;
    s.loopOff = true;
    live.runsOn = false;
    CHECK (hostPositionWrap (s, songLength, live).at == (double) songLength);
    CHECK (! hostLooping (s, live));
    CHECK (hostPositionWrap (s, songLength).at == 0.0);
    CHECK (hostLooping (s));
    // the region looping: its points, unless a recording / bounce plays through it
    s.loopOff = false;
    CHECK (hostPositionWrap (s, songLength, live).at == (double) bar && hostLooping (s, live));
    live.noLoopRegion = true;
    live.runsOn = true;
    CHECK (hostPositionWrap (s, songLength, live).at == 0.0 && ! hostLooping (s, live));
    // Pattern mode: unchanged
    s.mode = PlayMode::pattern;
    HostRun patternRun;
    patternRun.live = true;
    CHECK (hostPositionWrap (s, songLength, patternRun).at == hostPositionWrap (s, songLength).at);
}
