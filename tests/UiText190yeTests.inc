// Round 190ye (0.1.35, audit batch B13 + owner items): Live's default set for a new Clip-launch song (X2,
// core/LiveNewSet.h makeDefaultSet). The UI parts (ARA editor Detached, the bridged-editor stand-in, the Mixer's name
// column, the Session meters' 60 Hz step, the workspace's middle click) are driven by --round190yetest.

#include "core/LiveNewSet.h"
#include "core/Templates.h"

TEST (uitext190ye_live_default_set_two_midi_two_audio)
{
    using namespace lynx;
    auto song = makeNewProject();
    const auto bpm = song.bpm;
    const auto masterEffects = song.mixer[0].effects.size();
    livenewset::makeDefaultSet (song);
    // Live 12's DefaultLiveSet.als: 1 MIDI, 2 MIDI, 3 Audio, 4 Audio, returns A Reverb / B Delay, the Main
    CHECK (song.mixer.size() == 1 + 4 + 2);
    CHECK (song.mixer[0].effects.size() == masterEffects && song.bpm == bpm); // (LYNX's new-project Master and tempo kept)
    const char* names[] { "1 MIDI", "2 MIDI", "3 Audio", "4 Audio" };
    for (int t = 0; t < 4; ++t)
    {
        const auto& row = song.playlistTracks[(std::size_t) t];
        CHECK (row.name == names[t]);
        CHECK (song.mixer[(std::size_t) t + 1].name == names[t]);
        CHECK (row.mixerTrack == t + 1);
        CHECK (row.mode == (t < 2 ? PlaylistTrackMode::instrument : PlaylistTrackMode::audio));
        CHECK (row.colour == alsLiveColour (t == 0 ? 19 : t == 1 ? 18 : t == 2 ? 20 : 21) && row.colour != 0);
    }
    CHECK (song.channels.size() == 2);
    if (song.channels.size() == 2)
        for (int c = 0; c < 2; ++c)
        {
            CHECK (song.channels[(std::size_t) c].name == names[c]);
            CHECK (song.channels[(std::size_t) c].mixerTrack == c + 1);
            CHECK (song.playlistTracks[(std::size_t) c].channel == c);
        }
    for (std::size_t t = 4; t < song.playlistTracks.size(); ++t)
        CHECK (song.playlistTracks[t].mode == PlaylistTrackMode::unassigned);
    CHECK (song.playlist.empty() && song.patterns.size() == 1 && song.patterns[0].notes.empty());
    const auto returns = sessionmixer::returnsOf (song);
    CHECK (returns.size() == 2);
    if (returns.size() == 2)
        CHECK (song.mixer[(std::size_t) returns[0]].name == "Reverb" && song.mixer[(std::size_t) returns[1]].name == "Delay");
    // every insert still goes to the Master: nothing is routed elsewhere
    for (std::size_t m = 1; m < 5; ++m)
        CHECK (song.mixer[m].sends.empty() || std::none_of (song.mixer[m].sends.begin(), song.mixer[m].sends.end(),
                                                            [&] (const auto& s) { return std::find (returns.begin(), returns.end(), s.target) != returns.end(); }));
}

// X4 (owner decision): the Session meters step at most 60 times a second whatever the display's rate, and a 60 Hz
// display's frames (with jitter) are never skipped (ui/MeterStep.h)
#include "ui/MeterStep.h"

namespace uitext190ye
{
inline int steps (double hz, double seconds, double jitterMs = 0.0)
{
    lynx::ui::MeterStep m;
    int n = 0;
    const auto frames = (int) (hz * seconds);
    for (int f = 0; f < frames; ++f)
    {
        const auto jitter = jitterMs * ((f * 7919) % 11 - 5) / 5.0; // (a fixed spread in -jitter..+jitter)
        if (m.due (1000.0 + f * 1000.0 / hz + jitter))
            ++n;
    }
    return n;
}
} // namespace uitext190ye

TEST (uitext190ye_session_meters_step_at_most_60_hz)
{
    using uitext190ye::steps;
    // 10 s of frames: 144 Hz and 240 Hz displays step 600 times (was 1440 / 2400), 120 Hz too
    for (const auto hz : { 120.0, 144.0, 165.0, 240.0 })
    {
        const auto n = steps (hz, 10.0);
        CHECK (n >= 595 && n <= 605);
    }
    // 60 Hz and below: every frame, also with 3 ms of jitter
    CHECK (steps (60.0, 10.0) == 600);
    CHECK (steps (60.0, 10.0, 3.0) == 600);
    CHECK (steps (59.94, 10.0, 3.0) == (int) (59.94 * 10.0));
    CHECK (steps (30.0, 10.0) == 300);
    // after a pause (the grid hidden) the next frame steps at once, then the cap holds
    lynx::ui::MeterStep m;
    CHECK (m.due (1000.0));
    CHECK (m.due (50000.0));
    CHECK (! m.due (50000.0 + 1000.0 / 144.0));
}
