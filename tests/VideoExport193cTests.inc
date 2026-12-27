// --- The picture of an exported mix (core/VideoExport.h, issue #579, round 193c)

#include "core/VideoExport.h"
#include "core/VideoFrameWalk.h"

namespace videoexport193c
{
inline lynx::VideoClip clip (const char* path, double start, double length, double offset = 0.0, double duration = 0.0)
{
    lynx::VideoClip c;
    c.path = path;
    c.start = start;
    c.length = length;
    c.offset = offset;
    c.duration = duration > 0.0 ? duration : length;
    return c;
}

// 120 bpm, 4/4: a bar is 2 s. One pattern clip of `bars` bars
inline lynx::Song song (int bars)
{
    auto s = lynx::Song::makeDefault();
    s.bpm = 120.0;
    s.mode = lynx::PlayMode::song;
    s.playlist.clear();
    s.patterns[0].notes.clear();
    if (bars > 0)
    {
        lynx::Clip c;
        c.length = bars * s.barTicks();
        s.playlist.push_back (c);
    }
    s.video.rate = { 25, 1, false };
    return s;
}

inline void marker (lynx::Song& s, int bar, int action, const char* name = "")
{
    lynx::Marker m;
    m.tick = bar * s.barTicks();
    m.action = action;
    m.name = name;
    s.addMarker (m);
}

// what is seen `at` seconds into the file: "path@seconds", "" = black
inline std::string seen (const std::vector<lynx::videoexport::Part>& parts, double at)
{
    for (const auto& p : parts)
        if (at >= p.at && at < p.at + p.length)
        {
            char text[64];
            std::snprintf (text, sizeof (text), "%s@%.2f", p.path.c_str(), p.from + at - p.at);
            return p.path.empty() ? "" : text;
        }
    return "outside";
}

struct Made
{
    double total = 0.0;
    std::vector<lynx::videoexport::Part> parts;
};
inline Made make (const lynx::Song& s, const lynx::exportopts::Options& o, double audio, double delay = 0.0)
{
    const auto played = lynx::videoexport::sections (s, o, delay);
    Made m;
    m.total = lynx::videoexport::length (s, o, played, audio);
    m.parts = lynx::videoexport::picture (s.videoTracks, played, m.total);
    return m;
}
inline bool near (double a, double b) { return std::abs (a - b) < 1e-3; }
} // namespace videoexport193c

TEST (videoexport193c_every_track_as_the_window_shows_it)
{
    using namespace videoexport193c;
    auto s = song (10); // 20 s
    s.videoTracks.resize (3);
    s.videoTracks[0].clips = { clip ("top", 4.0, 2.0, 1.0, 9.0) };
    s.videoTracks[1].muted = true;
    s.videoTracks[1].clips = { clip ("off", 0.0, 60.0) };
    s.videoTracks[2].clips = { clip ("low", 2.0, 10.0), clip ("last", 14.0, 11.0) };
    const auto m = make (s, {}, 20.0);
    CHECK (near (m.total, 25.0)); // (the last clip's end; the muted track's 60 s don't count)
    CHECK (seen (m.parts, 1.0) == "" && seen (m.parts, 3.0) == "low@1.00" && seen (m.parts, 5.0) == "top@2.00");
    CHECK (seen (m.parts, 7.0) == "low@5.00" && seen (m.parts, 13.0) == "" && seen (m.parts, 24.0) == "last@10.00");
    CHECK (! lynx::videoexport::copies (m.parts, 25.0));
    // nothing left out, nothing twice
    double at = 0.0;
    for (const auto& p : m.parts)
    {
        CHECK (near (p.at, at));
        at += p.length;
    }
    CHECK (near (at, m.total));
    // the mix's tail is longer than the video: black
    CHECK (near (make (s, {}, 30.0).total, 30.0) && seen (make (s, {}, 30.0).parts, 28.0) == "");
}

TEST (videoexport193c_follows_the_sections_the_mix_plays)
{
    using namespace videoexport193c;
    using lynx::exportopts::Range;
    auto s = song (10); // 20 s
    s.videoTracks.resize (1);
    s.videoTracks[0].clips = { clip ("v", 0.0, 20.0) };
    lynx::exportopts::Options o;

    // silence at the start: the picture waits with the music
    o.leadSeconds = 1.5;
    auto m = make (s, o, 21.5, 1.5);
    CHECK (near (m.total, 21.5) && seen (m.parts, 1.0) == "" && seen (m.parts, 5.0) == "v@3.50");
    o.leadSeconds = 0.0;

    // "Play" twice: the second time shows it again
    o.loops = 2;
    m = make (s, o, 40.0);
    CHECK (near (m.total, 40.0) && seen (m.parts, 5.0) == "v@5.00" && seen (m.parts, 25.0) == "v@5.00");
    // a video longer than the music goes on after the last time only
    s.videoTracks[0].clips = { clip ("v", 0.0, 26.0) };
    m = make (s, o, 40.0);
    CHECK (near (m.total, 46.0) && seen (m.parts, 21.0) == "v@1.00" && seen (m.parts, 45.0) == "v@25.00");
    o.loops = 1;

    // a selection: exactly that part, whatever comes after it
    s.loopStart = 2 * s.barTicks();
    s.loopEnd = 5 * s.barTicks();
    o.range = Range::selection;
    m = make (s, o, 6.0);
    CHECK (near (m.total, 6.0) && m.parts.size() == 1 && seen (m.parts, 1.0) == "v@5.00");
    o.loops = 3;
    m = make (s, o, 18.0);
    CHECK (near (m.total, 18.0) && seen (m.parts, 7.0) == "v@5.00" && seen (m.parts, 13.0) == "v@5.00");
    o = {};
    o.range = Range::pattern;
    CHECK (lynx::videoexport::sections (s, o, 0.0).empty() && ! lynx::videoexport::showsVideo (s, o));
}

TEST (videoexport193c_follows_start_and_skip_markers)
{
    using namespace videoexport193c;
    auto s = song (10); // 20 s
    s.videoTracks.resize (1);
    s.videoTracks[0].clips = { clip ("v", 0.0, 22.0) };
    s.exportMarkers = true;
    marker (s, 1, lynx::Marker::start, "Start"); // 2 s
    auto m = make (s, {}, 18.0);
    CHECK (near (lynx::videoexport::sections (s, {}, 0.0).front().song, 2.0) && seen (m.parts, 1.0) == "v@3.00");
    CHECK (near (m.total, 20.0)); // (to the clip's end, 22 s of the song)
    // a Marker skip leaves bars 5 and 6 (8..12 s) out: the picture jumps with the music, and the last section goes on
    s = song (10);
    s.videoTracks.resize (1);
    s.videoTracks[0].clips = { clip ("v", 0.0, 22.0) };
    s.exportMarkers = true;
    marker (s, 4, lynx::Marker::markerSkip, "Skip");
    marker (s, 6, lynx::Marker::none, "Here");
    lynx::exportopts::Options twice;
    twice.loops = 2;
    m = make (s, twice, 36.0, 1.0);
    CHECK (seen (m.parts, 0.5) == "" && seen (m.parts, 8.5) == "v@7.50" && seen (m.parts, 9.5) == "v@12.50");
    // =START and =END cut the export to the part between them
    s = song (10);
    s.videoTracks.resize (1);
    s.videoTracks[0].clips = { clip ("v", 0.0, 22.0) };
    marker (s, 2, lynx::Marker::none, "=START");
    marker (s, 6, lynx::Marker::none, "=END");
    m = make (s, {}, 8.0);
    CHECK (near (m.total, 8.0) && m.parts.size() == 1 && seen (m.parts, 1.0) == "v@5.00");
}

TEST (videoexport193c_tempo_changes_and_only_videos)
{
    using namespace videoexport193c;
    auto s = song (0);
    s.videoTracks.resize (1);
    s.videoTracks[0].clips = { clip ("v", 1.0, 9.0) };
    // no music: the video whole, each time
    lynx::exportopts::Options o;
    auto m = make (s, o, 2.0);
    CHECK (near (m.total, 10.0) && seen (m.parts, 0.5) == "" && seen (m.parts, 3.0) == "v@2.00");
    o.loops = 2;
    m = make (s, o, 4.0);
    CHECK (near (m.total, 20.0) && seen (m.parts, 10.5) == "" && seen (m.parts, 13.0) == "v@2.00");
    CHECK (! lynx::videoexport::hasMusic (s, {}) && lynx::videoexport::showsVideo (s, {}));
    // music: only what is in the range and sounds
    s = song (4);
    s.videoTracks.resize (1);
    s.videoTracks[0].clips = { clip ("v", 10.0, 5.0) };
    CHECK (! lynx::videoexport::hasMusic (s, {})); // (an empty pattern)
    lynx::Note n;
    n.length = 240;
    s.patterns[0].notes.push_back (n);
    CHECK (lynx::videoexport::hasMusic (s, {}) && lynx::videoexport::showsVideo (s, {}));
    s.playlist[0].muted = true;
    CHECK (! lynx::videoexport::hasMusic (s, {}));
    s.playlist[0].muted = false;
    o = {};
    o.range = lynx::exportopts::Range::selection;
    s.loopStart = 5 * s.barTicks(); // 10..12 s: the video, no music
    s.loopEnd = 6 * s.barTicks();
    CHECK (! lynx::videoexport::hasMusic (s, o) && lynx::videoexport::showsVideo (s, o));
    s.loopStart = 0; // 0..8 s: music, no video
    s.loopEnd = 4 * s.barTicks();
    CHECK (lynx::videoexport::hasMusic (s, o) && ! lynx::videoexport::showsVideo (s, o));
}

TEST (videoexport193c_when_the_picture_is_copied)
{
    using namespace videoexport193c;
    using lynx::videoexport::copies;
    auto s = song (5); // 10 s
    s.videoTracks.resize (1);
    auto& clips = s.videoTracks[0].clips;
    clips = { clip ("v", 0.0, 30.0) };
    CHECK (copies (make (s, {}, 10.0).parts, 25.0));
    clips = { clip ("v", 0.0, 4.0) }; // (shorter than the music: it ends with its file, as before)
    CHECK (copies (make (s, {}, 10.0).parts, 25.0));
    clips = { clip ("v", 0.0, 4.0, 0.0, 30.0) }; // (cut shorter than its file: the rest must not be seen)
    CHECK (! copies (make (s, {}, 10.0).parts, 25.0));
    clips = { clip ("v", 0.0, 4.0), clip ("w", 5.0, 5.0) };
    CHECK (! copies (make (s, {}, 10.0).parts, 25.0));
    clips = { clip ("v", 0.0, 4.0, 0.0, 9.0), clip ("v", 4.0, 5.0, 4.0, 9.0) }; // (split, not moved)
    CHECK (copies (make (s, {}, 10.0).parts, 25.0));
    clips = { clip ("v", 1.0, 30.0) };
    CHECK (! copies (make (s, {}, 10.0).parts, 25.0));
    clips = { clip ("v", 0.0, 29.0, 1.0, 30.0) };
    CHECK (! copies (make (s, {}, 10.0).parts, 25.0));
    s.loopStart = s.barTicks(); // a selection from the clip's start
    s.loopEnd = 3 * s.barTicks();
    clips = { clip ("v", 2.0, 30.0) };
    lynx::exportopts::Options o;
    o.range = lynx::exportopts::Range::selection;
    CHECK (copies (make (s, o, 4.0).parts, 25.0));
    o.loops = 2;
    CHECK (! copies (make (s, o, 8.0).parts, 25.0));
}

TEST (videoexport193c_frames_and_sizes)
{
    using namespace lynx::videoexport;
    // 29.97: no frame lost or made twice over many parts
    const auto fps = 30000.0 / 1001.0;
    std::vector<Part> parts;
    for (int i = 0; i < 100; ++i)
        parts.push_back ({ i % 3 == 0 ? "" : "v", 5.0, i * 0.7373, 0.7373, 0.0 });
    const auto list = shots (parts, 73.73, fps);
    std::int64_t frames = 0;
    for (std::size_t i = 0; i < list.size(); ++i)
    {
        CHECK (std::abs ((double) frames / fps - parts[i].at) <= 0.5 / fps + 1e-9);
        if (! list[i].path.empty()) // its first picture is the one of that moment
            CHECK (std::abs (list[i].from - (5.0 + (double) frames / fps - parts[i].at)) < 1e-9);
        frames += list[i].frames;
    }
    CHECK (list.size() == 100 && frames == (std::int64_t) std::ceil (73.73 * fps));
    // parts shorter than a frame
    CHECK (shots ({ { "a", 0.0, 0.0, 0.01, 0.0 }, { "b", 0.0, 0.01, 1.0, 0.0 } }, 1.01, 25.0).size() == 1);

    const auto is = [] (Fit f, int w, int h, int x, int y) { return f.width == w && f.height == h && f.x == x && f.y == y; };
    CHECK (is (fit (1920, 1080, 1280, 720), 1280, 720, 0, 0));
    CHECK (is (fit (640, 480, 1280, 720), 960, 720, 160, 0));
    CHECK (is (fit (1080, 1920, 1280, 720), 406, 720, 436, 0));
    CHECK (is (fit (1920, 800, 1280, 720), 1280, 534, 0, 92));
    CHECK (is (fit (321, 241, 320, 240), 320, 240, 0, 0)); // (its own odd line: no black edge)
    CHECK (is (fit (0, 0, 320, 240), 320, 240, 0, 0));
}

TEST (videoexport193c_ffmpeg_report_of_a_turned_video)
{
    const auto info = lynx::video::parseFfmpegReport (
        "  Duration: 00:00:04.00, start: -0.021000, bitrate: 100 kb/s\n"
        "  Stream #0:0[0x1](und): Video: h264 (High) (avc1 / 0x31637661), yuv420p(tv, bt470bg/bt470bg/smpte170m, progressive), 1920x1080 [SAR 4:3 DAR 64:27], 29.97 fps, 30k tbn (default)\n"
        "      Side data:\n"
        "        displaymatrix: rotation of -90.00 degrees\n"
        "  Stream #0:1[0x2](und): Audio: aac (LC), 48000 Hz, stereo, fltp\n");
    CHECK (info.width == 1080 && info.height == 1920 && info.hasAudio && std::abs (info.pixelAspect - 0.75) < 1e-9 && info.matrix == "bt470bg");
    CHECK (info.start == -0.021 && info.duration == 4.0);
    const auto half = lynx::video::parseFfmpegReport ("  Stream #0:0: Video: h264, yuv420p, 640x360, 25 fps\n    displaymatrix: rotation of 180.00 degrees\n");
    CHECK (half.width == 640 && half.height == 360 && half.matrix.empty() && half.pixelAspect == 1.0);
}

// The picture of a still place, for a decoder like macOS' (a jump into a frame gives it the jump's time) and one like Windows'
// (a jump goes back to a key frame, every frame has its own time)
TEST (videoexport193c_a_frame_lasts_until_the_next_one)
{
    using lynx::video::FrameWalk;
    struct Film
    {
        std::vector<double> starts;
        bool cutsTheFirst = false;
        std::size_t at = 0;
        double jump = 0.0;
        void seek (double t)
        {
            jump = t;
            at = 0;
            while (at + 1 < starts.size() && starts[at + 1] <= t)
                ++at;
            if (! cutsTheFirst)
                at -= at % 12; // (the key frame before it)
        }
        bool next (FrameWalk::Frame& f)
        {
            if (at >= starts.size())
                return false;
            f.w = (int) at; // (which one it is)
            f.time = cutsTheFirst ? std::max (starts[at], jump) : starts[at];
            ++at;
            return true;
        }
    };
    std::vector<double> even, uneven;
    for (int i = 0; i < 75; ++i)
        even.push_back (i / 25.0);
    for (double t = 0.0; t < 3.0; t += uneven.size() % 7 == 3 ? 0.6 : 0.028 + 0.01 * (double) (uneven.size() % 5))
        uneven.push_back (t);
    for (const auto& starts : { even, uneven })
        for (const auto cuts : { true, false })
        {
            Film film { starts, cuts };
            FrameWalk walk ([&film] (FrameWalk::Frame& f) { return film.next (f); });
            // as FrameDecoder::runNative asks for a still picture
            const auto shown = [&] (double t) {
                if (walk.covers (t, false, 0.04))
                    return walk.held().w;
                if (! walk.holds() || t < walk.held().time - FrameWalk::close || t > walk.lastRead() + 2.0)
                {
                    film.seek (t);
                    walk.jumped();
                }
                while (walk.isLater (t, false, 0.04))
                    if (! walk.advance())
                        break;
                return walk.held().w;
            };
            const auto right = [&] (double t) {
                int i = 0;
                while (i + 1 < (int) starts.size() && starts[(std::size_t) i + 1] <= t + FrameWalk::close)
                    ++i;
                return i;
            };
            auto wrong = 0;
            // from every place: to the next frame's own start (a step on) and back, 40 ms on and back, far on, and there again
            for (double t = 0.0; t < 3.2; t += 0.005)
            {
                const auto on = starts[std::min (starts.size() - 1, (std::size_t) right (t) + 1)];
                for (const auto place : { t, on, t, t + 0.04, t, std::max (0.0, t - 0.04), t, t + 0.7, t })
                    wrong += shown (place) != right (place) ? 1 : 0;
            }
            CHECK (wrong == 0);
            CHECK (shown (2.99) == (int) starts.size() - 1 && walk.isLast()); // (the last one)
            CHECK (shown (5.0) == (int) starts.size() - 1);
        }
    // playing: nothing is read ahead, and a frame stays for its nominal length
    Film film { even, false };
    auto reads = 0;
    FrameWalk walk ([&] (FrameWalk::Frame& f) { ++reads; return film.next (f); });
    CHECK (walk.isLater (0.0, true, 0.04) && walk.advance() && walk.covers (0.03, true, 0.04) && reads == 1);
    CHECK (! walk.isLater (0.03, true, 0.04) && reads == 1);
    CHECK (walk.isLater (0.04, true, 0.04) && walk.advance() && walk.held().w == 1 && reads == 2);
}
