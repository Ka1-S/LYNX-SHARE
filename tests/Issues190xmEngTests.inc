// Round 190xm, part "eng" (0.1.35 GitHub issues): engine bugs.
// #496 "Abnormally high polyphony count": the toolbar's POLY (RackRenderer::voicesSounding) counted every note off of a
// channel as a releasing voice until the whole channel fell silent; a channel that never does (a melody on a long
// sample, a pad) made it climb for ever (167 at the end of a beat that FL 11 showed at 13-16). FL's readout is the
// count of its voice pool (REA 190oa R1): each voice from its note on until its release has ended.

#include "core/StripSilence.h"
#include "core/ClipFollow.h"

namespace xm190eng
{
using namespace lynx;

// `notes` back-to-back 1/8 notes (0.25 s) of a monophonic line (keys cycling over five) on one channel of `kind`,
// playing a sine of `seconds` when it is a Sampler; the most voices the renderer reported in any block, and the count
// at the end
inline int peakPolyphony (InstrumentKind kind, int notes, int* last = nullptr, double seconds = 4.0)
{
    auto data = std::make_shared<SampleData>();
    const int total = (int) (48000 * seconds);
    data->sampleRate = 48000.0;
    data->left.resize ((std::size_t) total);
    data->right.resize ((std::size_t) total);
    for (int i = 0; i < total; ++i)
        data->left[(std::size_t) i] = data->right[(std::size_t) i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 440.0 * i / 48000.0);
    Song song;
    song.bpm = 120.0;
    song.mixer = Song::defaultMixer (1);
    ChannelDef ch;
    ch.instrument = kind;
    ch.samplePath = "/xm190eng/sine.wav";
    ch.mixerTrack = 1;
    song.channels.push_back (ch);
    auto& p = song.patterns.emplace_back();
    const std::int64_t eighth = ppq / 2;
    p.lengthTicks = std::max<std::int64_t> (4 * ppq, ((notes * eighth + 4 * ppq - 1) / (4 * ppq)) * 4 * ppq);
    static constexpr int keys[] = { 60, 62, 64, 65, 67 };
    for (int k = 0; k < notes; ++k)
        p.notes.push_back ({ k * eighth, eighth, 0, keys[k % 5], 0.8f });
    Clip c;
    c.kind = ClipKind::pattern;
    c.pattern = 0;
    c.length = p.lengthTicks;
    song.playlist.push_back (c);
    song.mode = PlayMode::song;
    const auto provide = [&] (const std::string&) { return std::shared_ptr<const SampleData> (data); };
    std::shared_ptr<const RackState> state = RackState::build (song, nullptr, 48000.0, provide);
    RackRenderer renderer;
    renderer.prepare (48000.0, 512);
    const auto tps = ticksPerSample (song.bpm, 48000.0);
    std::vector<float> l (512), r (512);
    int peak = 0;
    const auto end = (int) ((double) (notes * eighth) / tps);
    for (int pos = 0; pos < end; pos += 512)
    {
        renderer.process (state.get(), true, pos * tps, 512, l.data(), r.data());
        peak = std::max (peak, renderer.voicesSounding());
    }
    if (last != nullptr)
        *last = renderer.voicesSounding();
    return peak;
}
} // namespace xm190eng

// a Sampler playing a monophonic line: FL's Sampler without a volume envelope plays each note's sample on to its end
// after the note's end (REA_rodada76 §6), so its voices overlap for as long as the sample lasts — a 0.2 s sample: one
// voice (two at a change, with the declick), a 4 s sample under 0.25 s notes: 16 voices at most —, and the count is
// that, whatever the song's length; before, every note off was counted until the channel fell silent (64 notes: 64)
TEST (xm190eng_496_a_monophonic_sampler_line_keeps_a_small_polyphony)
{
    using namespace xm190eng;
    for (const auto kind : { InstrumentKind::sampler, InstrumentKind::audioClip }) // (and an audio clip channel's notes)
    {
        int last = 0;
        const auto shortSample = peakPolyphony (kind, 64, &last, 0.2);
        if (shortSample > 2 || last > 2)
            std::printf ("  kind %d, 0.2 s sample: peak polyphony %d, at the end %d\n", (int) kind, shortSample, last);
        CHECK (shortSample >= 1 && shortSample <= 2);
        CHECK (last <= 2);
        const auto longSample = peakPolyphony (kind, 64, &last, 4.0);
        if (longSample > 17 || last > 17)
            std::printf ("  kind %d, 4 s sample: peak polyphony %d, at the end %d\n", (int) kind, longSample, last);
        CHECK (longSample >= 1 && longSample <= 17); // (4 s / 0.25 s, + the one starting)
        CHECK (last <= 17);
    }
}

// the count doesn't grow with the song's length: 16 notes and 128 notes of the same line peak alike
TEST (xm190eng_496_polyphony_does_not_grow_with_the_song)
{
    using namespace xm190eng;
    for (const auto kind : { InstrumentKind::sampler, InstrumentKind::synth, InstrumentKind::sakura })
    {
        const auto shortLine = peakPolyphony (kind, 16), longLine = peakPolyphony (kind, 128);
        if (longLine > shortLine + 1 || longLine > 17)
            std::printf ("  kind %d: peak %d over 16 notes, %d over 128\n", (int) kind, shortLine, longLine);
        CHECK (longLine <= shortLine + 1);
        CHECK (longLine <= 17);
    }
}

// #493 "Complete loss of playlist/mixer audio output after Strip Silence + Ctrl+Z + deleting a track": the Simple layout's
// stems (audio clip channels on audio tracks linked to inserts 1…7), Split at silence on all of them, Undo, Delete of
// track 6, Play; and clips deleted while playing. The renderer is fed the snapshots the engine publishes (each built from
// the running one), as the device callback plays them: the real-time path and render-ahead.
namespace xm190eng
{
// stem `c`: a 6 s file at 44.1 kHz, a tone for the first half of each second, silence in the other half
inline std::shared_ptr<SampleData> stemData (int c)
{
    auto data = std::make_shared<SampleData>();
    const int total = 44100 * 6;
    data->sampleRate = 44100.0;
    data->left.resize ((std::size_t) total);
    data->right.resize ((std::size_t) total);
    const auto hz = 110.0 * (c + 2);
    for (int i = 0; i < total; ++i)
        data->left[(std::size_t) i] = data->right[(std::size_t) i]
            = (i % 44100) < 22050 ? 0.2f * (float) std::sin (2.0 * 3.141592653589793 * hz * i / 44100.0) : 0.0f;
    return data;
}

struct Stems
{
    Song song;
    std::vector<std::shared_ptr<SampleData>> data;
    std::function<std::shared_ptr<const SampleData> (const std::string&)> provide;
};

// 7 Simple audio tracks (track t linked to insert t + 1), a stem on each, 120 BPM (1 s = 2 beats); 11 inserts
inline Stems makeStems()
{
    Stems s;
    s.song.bpm = 120.0;
    s.song.mixer = Song::defaultMixer (11);
    s.song.linkTracksToMixer = true;
    for (int t = 0; t < 7; ++t)
    {
        s.data.push_back (stemData (t));
        ChannelDef ch;
        ch.name = "Stem " + std::to_string (t + 1);
        ch.instrument = InstrumentKind::audioClip;
        ch.samplePath = "/xm190eng/stem" + std::to_string (t) + ".wav";
        ch.mixerTrack = t + 1;
        s.song.channels.push_back (ch);
        PlaylistTrack pt;
        pt.name = "Track " + std::to_string (t + 1);
        pt.mode = PlaylistTrackMode::audio;
        pt.mixerTrack = t + 1;
        s.song.playlistTracks.push_back (pt);
        s.song.mixer[(std::size_t) t + 1].name = pt.name;
        Clip c;
        c.kind = ClipKind::audio;
        c.channel = t;
        c.track = t;
        c.start = 0;
        c.length = 12 * ppq; // (6 s)
        s.song.playlist.push_back (c);
    }
    s.song.mode = PlayMode::song;
    auto files = s.data;
    s.provide = [files] (const std::string& path) -> std::shared_ptr<const SampleData> {
        for (std::size_t c = 0; c < files.size(); ++c)
            if (path == "/xm190eng/stem" + std::to_string (c) + ".wav")
                return files[c];
        return nullptr;
    };
    return s;
}

// Split at silence on every stem clip: the tone halves of each second kept (beats 0-1, 2-3, ...)
inline void stripSilence (Song& song)
{
    const auto clips = (int) song.playlist.size();
    for (int i = 0; i < clips; ++i)
    {
        std::vector<stripsilence::Span> pieces;
        for (std::int64_t b = 0; b < 12; b += 2)
            pieces.push_back ({ b * ppq, (b + 1) * ppq });
        stripsilence::splitClip (song.playlist.edit(), i, pieces);
    }
}

inline double rms (const std::vector<float>& x, std::size_t from, std::size_t to)
{
    double e = 0.0;
    to = std::min (to, x.size());
    for (auto i = from; i < to; ++i)
        e += (double) x[i] * x[i];
    return to > from ? std::sqrt (e / (double) (to - from)) : 0.0;
}
} // namespace xm190eng

// Strip silence, Undo, delete track 6 (index 5) while stopped, then Play: everything left sounds as a fresh build of the
// same song does (real-time path and render-ahead)
TEST (xm190eng_493_strip_silence_undo_delete_track_then_play_is_heard)
{
    using namespace xm190eng;
    auto stems = makeStems();
    const auto original = stems.song;
    auto edited = original;
    noteedit::removeTrack (edited, 5);
    // the reference: the final song built fresh, played from the start
    const int block = 512, blocks = 400; // (~4.6 s)
    const auto tps = ticksPerSample (original.bpm, 44100.0);
    std::vector<float> refL, refR;
    {
        auto st = RackState::build (edited, nullptr, 44100.0, stems.provide);
        RackRenderer r;
        r.prepare (44100.0, 2048);
        refL.assign ((std::size_t) block * blocks, 0.0f);
        refR = refL;
        for (int k = 0; k < blocks; ++k)
            r.process (st.get(), true, k * block * tps, block, refL.data() + (std::size_t) k * block, refR.data() + (std::size_t) k * block);
    }
    CHECK (rms (refL, 0, 22050) > 0.01);

    for (const auto ahead : { false, true })
    {
        // the engine's snapshots, each from the one before: open, play 1 s, stop, split, undo, delete, play from 0
        std::vector<std::unique_ptr<const RackState>> kept;
        auto current = RackState::build (original, nullptr, 44100.0, stems.provide);
        ra190gq::AheadRig rig (original, 0, {});
        rig.exchange.publish (RackState::build (original, nullptr, 44100.0, stems.provide));
        RackRenderer plain;
        plain.prepare (44100.0, 2048);
        ra190gq::Callback cb (original, block, 0.0);
        std::vector<float> l (block), r (block), outL, outR;
        double position = 0.0;
        const auto run = [&] (int count, bool playing, bool keep) {
            for (int k = 0; k < count; ++k)
            {
                if (ahead)
                {
                    cb.position = position;
                    rig.block (cb, position, block, tps, l.data(), r.data(), playing);
                }
                else
                    plain.process (current.get(), playing, position, block, l.data(), r.data());
                if (playing)
                    position += block * tps;
                if (keep)
                {
                    outL.insert (outL.end(), l.begin(), l.end());
                    outR.insert (outR.end(), r.begin(), r.end());
                }
            }
        };
        const auto publish = [&] (const Song& s) {
            if (ahead)
                rig.exchange.publish (RackState::build (s, rig.ahead.currentState(), 44100.0, stems.provide));
            else
            {
                auto next = RackState::build (s, current.get(), 44100.0, stems.provide);
                kept.push_back (std::move (current));
                current = std::move (next);
            }
        };
        run (86, true, false);  // play ~1 s
        run (8, false, false);  // stop
        auto split = original;
        stripSilence (split);
        CHECK (split.playlist.size() == 7 * 6);
        publish (split);
        run (8, false, false);
        publish (original);     // Ctrl+Z: the song before the split
        run (8, false, false);
        publish (edited);       // track 6 deleted
        run (8, false, false);
        position = 0.0;         // Play from the start
        run (blocks, true, true);
        const auto a = rms (outL, 0, outL.size()), b = rms (refL, 0, refL.size());
        if (std::abs (a - b) > 0.05 * b)
            std::printf ("  %s: rms %.4f after the edits, %.4f for the same song built fresh\n", ahead ? "render-ahead" : "real-time", a, b);
        CHECK (a > 0.5 * b);
        CHECK (std::abs (a - b) <= 0.05 * b);
    }
}

// clips deleted while the song plays (the second symptom: "the volume jumps louder and stays so"): what is left plays
// at the level a fresh build of the same song plays it, never louder
TEST (xm190eng_493_clips_deleted_while_playing_never_play_louder)
{
    using namespace xm190eng;
    auto stems = makeStems();
    auto split = stems.song;
    stripSilence (split);
    const int block = 512, blocks = 520; // (~6 s)
    const auto tps = ticksPerSample (split.bpm, 44100.0);
    for (const auto follow : { false, true })
    for (const auto ahead : { false, true })
    {
        clipfollow::enabled().store (follow); // (false: as 0.1.34 played it)
        auto song = split;
        std::vector<std::unique_ptr<const RackState>> kept;
        auto current = RackState::build (song, nullptr, 44100.0, stems.provide);
        ra190gq::AheadRig rig (song, 0, { 0 });
        rig.exchange.publish (RackState::build (song, nullptr, 44100.0, stems.provide));
        RackRenderer plain;
        plain.prepare (44100.0, 2048);
        ra190gq::Callback cb (song, block, 0.0);
        std::vector<float> l (block), r (block), outL;
        double position = 0.0;
        for (int k = 0; k < blocks; ++k)
        {
            if (k > 0 && k % 40 == 0 && song.playlist.size() > 7) // every ~0.46 s: the first clip of the list deleted
            {
                auto next = song;
                next.playlist.edit().erase (next.playlist.edit().begin());
                song = next;
                if (ahead)
                    rig.exchange.publish (RackState::build (song, rig.ahead.currentState(), 44100.0, stems.provide));
                else
                {
                    auto st = RackState::build (song, current.get(), 44100.0, stems.provide);
                    kept.push_back (std::move (current));
                    current = std::move (st);
                }
            }
            if (ahead)
            {
                cb.position = position;
                rig.block (cb, position, block, tps, l.data(), r.data(), true);
            }
            else
                plain.process (current.get(), true, position, block, l.data(), r.data());
            position += block * tps;
            outL.insert (outL.end(), l.begin(), l.end());
        }
        // the loudest 0.1 s against the loudest a single fresh render of the full split song reaches (every stem sounding)
        std::vector<float> fullL ((std::size_t) block * blocks), fullR (fullL.size());
        {
            auto st = RackState::build (split, nullptr, 44100.0, stems.provide);
            RackRenderer fresh;
            fresh.prepare (44100.0, 2048);
            for (int k = 0; k < blocks; ++k)
                fresh.process (st.get(), true, k * block * tps, block, fullL.data() + (std::size_t) k * block, fullR.data() + (std::size_t) k * block);
        }
        double loud = 0.0, full = 0.0;
        for (std::size_t w = 0; w + 4410 <= outL.size(); w += 4410)
        {
            loud = std::max (loud, rms (outL, w, w + 4410));
            full = std::max (full, rms (fullL, w, w + 4410));
        }
        if (loud > full * 1.02)
            std::printf ("  %s%s: loudest 0.1 s %.4f with clips deleted while playing, %.4f with all of them\n", ahead ? "render-ahead" : "real-time", follow ? "" : " (0.1.34)", loud, full);
        if (follow)
            CHECK (loud <= full * 1.02);
    }
    clipfollow::enabled().store (true);
}

// Split at silence WHILE the stems play, then Undo while they still play: the song is heard as it is after each edit
// (the parts cut away go quiet, nothing plays twice), real-time path and render-ahead
TEST (xm190eng_493_split_and_undo_while_playing_never_play_twice)
{
    using namespace xm190eng;
    auto stems = makeStems();
    const auto original = stems.song;
    auto split = original;
    stripSilence (split);
    const int block = 512, blocks = 480, splitAt = 60, undoAt = 240; // (~5.6 s; split at ~0.7 s, undo at ~2.8 s)
    const auto tps = ticksPerSample (original.bpm, 44100.0);
    // the references: fresh builds of the song as it is after each edit — the full song, and the split one (the split keeps
    // what sounds, the tones; from engine revision 16 each piece's sharp end also holds its last frame under FL's 10 ms end
    // fade, as FL ends a clip, round 190yk / 190yt)
    std::vector<float> refL ((std::size_t) block * blocks), refR (refL.size()), splitL (refL.size()), splitR (refL.size());
    for (const Song* song : std::array<const Song*, 2> { &original, &split })
    {
        auto st = RackState::build (*song, nullptr, 44100.0, stems.provide);
        RackRenderer fresh;
        fresh.prepare (44100.0, 2048);
        auto& outL = song == &original ? refL : splitL;
        auto& outR = song == &original ? refR : splitR;
        for (int k = 0; k < blocks; ++k)
            fresh.process (st.get(), true, k * block * tps, block, outL.data() + (std::size_t) k * block, outR.data() + (std::size_t) k * block);
    }
    for (const auto follow : { false, true })
    for (const auto ahead : { false, true })
    {
        clipfollow::enabled().store (follow); // (false: as 0.1.34 played it)
        std::vector<std::unique_ptr<const RackState>> kept;
        auto current = RackState::build (original, nullptr, 44100.0, stems.provide);
        ra190gq::AheadRig rig (original, 0, { 1 });
        rig.exchange.publish (RackState::build (original, nullptr, 44100.0, stems.provide));
        RackRenderer plain;
        plain.prepare (44100.0, 2048);
        ra190gq::Callback cb (original, block, 0.0);
        std::vector<float> l (block), r (block), outL;
        for (int k = 0; k < blocks; ++k)
        {
            if (k == splitAt || k == undoAt)
            {
                // (the split, then the Playlist's sort by start right after it, PlaylistComponent::sortClips: two snapshots
                // published between two blocks, the renderer only plays the second)
                const auto& s = k == splitAt ? split : original;
                auto sorted = s;
                std::stable_sort (sorted.playlist.edit().begin(), sorted.playlist.edit().end(),
                                  [] (const Clip& a, const Clip& b) { return a.start < b.start; });
                if (ahead)
                {
                    auto first = RackState::build (s, rig.ahead.currentState(), 44100.0, stems.provide);
                    auto second = RackState::build (sorted, first.get(), 44100.0, stems.provide);
                    rig.exchange.publish (std::move (first));
                    rig.exchange.publish (std::move (second));
                }
                else
                {
                    auto st = RackState::build (s, current.get(), 44100.0, stems.provide);
                    auto st2 = RackState::build (sorted, st.get(), 44100.0, stems.provide);
                    kept.push_back (std::move (current));
                    kept.push_back (std::move (st));
                    current = std::move (st2);
                }
            }
            // (the position as the device callback carries it: block after block, as render-ahead foresees it; k * block * tps
            // drifts from that by rounding and render-ahead then drops what it rendered ahead)
            const auto position = cb.position;
            cb.position += block * tps;
            if (ahead)
            {
                const auto flushes = rig.ahead.stats().flushes.load(), drains = rig.ahead.stats().drains.load();
                rig.block (cb, position, block, tps, l.data(), r.data(), true);
                if (std::getenv ("XM190ENG_VERBOSE") != nullptr && (rig.ahead.stats().flushes.load() != flushes || rig.ahead.stats().drains.load() != drains))
                    std::printf ("    block %d (%.2f s): flushes %d drains %d\n", k, k * block / 44100.0, (int) rig.ahead.stats().flushes.load(),
                                 (int) rig.ahead.stats().drains.load());
            }
            else
                plain.process (current.get(), true, position, block, l.data(), r.data());
            outL.insert (outL.end(), l.begin(), l.end());
        }
        // 0.1 s windows from 0.2 s after each edit: within 3 % of the fresh render of the song as it is then
        int worse = 0;
        double worst = 1.0;
        for (std::size_t w = (std::size_t) (splitAt * block + 8820); w + 4410 <= outL.size(); w += 4410)
        {
            const auto undone = (std::size_t) undoAt * block;
            if (w < undone + 8820 && w + 4410 > undone) // (the undo and the 0.2 s after it)
                continue;
            const auto& ref = w < undone ? splitL : refL;
            const auto a = rms (outL, w, w + 4410), b = rms (ref, w, w + 4410);
            if (b > 0.01 && (a > b * 1.03 || a < b * 0.97))
            {
                if (std::getenv ("XM190ENG_VERBOSE") != nullptr)
                    std::printf ("    %s%s %.2f s: %.2fx\n", ahead ? "ahead" : "plain", follow ? "" : " (0.1.34)", (double) w / 44100.0, a / b);
                ++worse;
                worst = std::abs (a / b - 1.0) > std::abs (worst - 1.0) ? a / b : worst;
            }
        }
        if (worse > 0)
            std::printf ("  %s%s: %d windows of 0.1 s off the fresh render after the edits, the worst %.2fx\n", ahead ? "render-ahead" : "real-time", follow ? "" : " (0.1.34)", worse, worst);
        if (follow)
            CHECK (worse == 0);
    }
    clipfollow::enabled().store (true);
}

// A stem clip moved to another track while it sounds: the play head is still inside the clip, so its sound goes on from
// there, once. A moved clip is not the same clip as before (its track changed): the old voice must end with its declick
// and a new voice starts at the play head. Before this check a move left the old voice sounding under the new one (twice
// as loud for the rest of the file).
TEST (xm190eng_493_moved_clip_while_playing_never_plays_twice)
{
    using namespace xm190eng;
    auto stems = makeStems();
    auto original = stems.song;
    original.playlist.edit().resize (1); // one stem (channel 0, track 0); the other stems' channels stay silent
    original.playlist.edit()[0].uid = 1001;
    const int block = 512, blocks = 460, moveAt = 80; // (~5.3 s; the move at ~0.93 s)
    const auto tps = ticksPerSample (original.bpm, 44100.0);
    auto moved = original;
    moved.playlist.edit()[0].track = 1; // the same clip, another audio track, same start and length
    std::vector<float> refL ((std::size_t) block * blocks), refR (refL.size());
    {
        auto st = RackState::build (moved, nullptr, 44100.0, stems.provide);
        RackRenderer fresh;
        fresh.prepare (44100.0, 2048);
        for (int k = 0; k < blocks; ++k)
            fresh.process (st.get(), true, k * block * tps, block, refL.data() + (std::size_t) k * block, refR.data() + (std::size_t) k * block);
    }
    for (const auto follow : { false, true })
    {
        clipfollow::enabled().store (follow);
        auto song = original;
        std::vector<std::unique_ptr<const RackState>> kept;
        auto current = RackState::build (song, nullptr, 44100.0, stems.provide);
        RackRenderer plain;
        plain.prepare (44100.0, 2048);
        std::vector<float> l (block), r (block), outL, outR;
        std::vector<int> voices;
        for (int k = 0; k < blocks; ++k)
        {
            if (k == moveAt)
            {
                song = moved;
                auto st = RackState::build (song, current.get(), 44100.0, stems.provide);
                kept.push_back (std::move (current));
                current = std::move (st);
            }
            plain.process (current.get(), true, k * block * tps, block, l.data(), r.data());
            outL.insert (outL.end(), l.begin(), l.end());
            outR.insert (outR.end(), r.begin(), r.end());
            voices.push_back (plain.voicesSounding());
        }
        int worse = 0;
        double worst = 0.0;
        for (std::size_t w = (std::size_t) moveAt * block + 8820; w + 4410 <= outL.size(); w += 4410)
        {
            const auto a = rms (outL, w, w + 4410), b = rms (refL, w, w + 4410);
            if (b > 0.01 && (a > b * 1.03 || a < b * 0.97))
            {
                ++worse;
                worst = std::max (worst, a / b);
            }
        }
        if (worse > 0)
            std::printf ("  moved clip while playing%s: %d windows of 0.1 s louder/different than one voice, the worst %.2fx; voices just after the move %d\n",
                         follow ? "" : " (clip follow off)", worse, worst, voices[(std::size_t) moveAt]);
        if (follow)
            CHECK (worse == 0);
    }
    clipfollow::enabled().store (true);
}

// A drag publishes the clip's new track on every mouse move while its stem sounds. Each move must not start a fresh voice
// under the one fading out from the previous move: the stem stays at one voice's level throughout the drag.
TEST (xm190eng_493_rapid_clip_moves_while_playing_keep_one_voice)
{
    using namespace xm190eng;
    auto stems = makeStems();
    auto song = stems.song;
    song.playlist.edit().resize (1); // one stem on track 0
    song.playlist.edit()[0].uid = 1002;
    const int block = 512, blocks = 220, moveAt = 60, moves = 31; // (~2.55 s; 31 track changes at ~0.70 s, one per block)
    const auto tps = ticksPerSample (song.bpm, 44100.0);
    // the same clip, unchanged, rendered as the level of one voice
    std::vector<float> refL ((std::size_t) block * blocks);
    {
        auto st = RackState::build (song, nullptr, 44100.0, stems.provide);
        RackRenderer fresh;
        fresh.prepare (44100.0, 2048);
        std::vector<float> r (block);
        for (int k = 0; k < blocks; ++k)
            fresh.process (st.get(), true, k * block * tps, block, refL.data() + (std::size_t) k * block, r.data());
    }
    for (const auto follow : { false, true })
    {
        clipfollow::enabled().store (follow);
        auto s = song;
        std::vector<std::unique_ptr<const RackState>> kept;
        auto current = RackState::build (s, nullptr, 44100.0, stems.provide);
        RackRenderer plain;
        plain.prepare (44100.0, 2048);
        std::vector<float> l (block), r (block), outL;
        std::vector<int> voices;
        for (int k = 0; k < blocks; ++k)
        {
            if (k >= moveAt && k < moveAt + moves)
            {
                s.playlist.edit()[0].track = ((k - moveAt) % 2 == 0) ? 1 : 0;
                RackState::Factories factories; // the engine's drag preview: the clip keeps its sounding voice
                factories.samples = stems.provide;
                factories.keepMovedClips = true;
                auto st = RackState::build (s, current.get(), 44100.0, factories);
                kept.push_back (std::move (current));
                current = std::move (st);
            }
            else if (k == moveAt + moves) // the release: one normal publish puts the voice at the clip's final place
            {
                auto st = RackState::build (s, current.get(), 44100.0, stems.provide);
                kept.push_back (std::move (current));
                current = std::move (st);
            }
            plain.process (current.get(), true, k * block * tps, block, l.data(), r.data());
            outL.insert (outL.end(), l.begin(), l.end());
            voices.push_back (plain.voicesSounding());
        }
        double loudest = 0.0, worst = 0.0;
        for (std::size_t w = (std::size_t) moveAt * block; w + 441 <= outL.size(); w += 441)
        {
            const auto a = rms (outL, w, w + 441), b = rms (refL, w, w + 441);
            if (b > 0.01)
            {
                loudest = std::max (loudest, a);
                worst = std::max (worst, a / b);
            }
        }
        const auto peakVoices = *std::max_element (voices.begin() + moveAt, voices.begin() + moveAt + moves + 1);
        std::printf ("  rapid clip moves while playing%s: loudest 10 ms %.2fx one voice, voices at most %d\n",
                     follow ? "" : " (clip follow off)", worst, peakVoices);
        if (follow)
            CHECK (worst <= 1.05);
    }
    clipfollow::enabled().store (true);
}

// PR #585's drag, sideways and onto a muted track (round 192e): the clip keeps its voice while the button is down, and the
// first snapshot after it (no Song change in between: the button is just up) plays the clip as a fresh start would.
TEST (xm190eng_585_a_clip_dragged_while_it_sounds_ends_at_its_place)
{
    using namespace xm190eng;
    struct Case { const char* name; std::int64_t ticks; int track; bool muted; };
    for (const auto& c : { Case { "to the right", 2 * ppq, 0, false }, Case { "to the left", -2 * ppq, 0, false }, Case { "right and two tracks down", ppq, 2, false },
                           Case { "past the play head", 8 * ppq, 0, false }, Case { "onto a muted track", 0, 1, true } })
    {
        auto stems = makeStems();
        auto song = stems.song;
        song.playlist.edit().resize (1);
        song.playlist.edit()[0].uid = 1003;
        song.playlist.edit()[0].start = 4 * ppq;
        song.playlistTracks[1].muted = c.muted;
        const int block = 512, moveAt = 260, moves = 20, blocks = 900; // (the drag at ~3 s, the clip starts at 2 s)
        const auto tps = ticksPerSample (song.bpm, 44100.0);
        RackState::Factories factories;
        factories.samples = stems.provide;
        std::vector<std::unique_ptr<const RackState>> kept;
        auto current = RackState::build (song, nullptr, 44100.0, factories);
        RackRenderer plain, fresh;
        plain.prepare (44100.0, 2048);
        fresh.prepare (44100.0, 2048);
        std::vector<float> l (block), r (block), out, want;
        for (int k = 0; k < blocks; ++k)
        {
            if (k >= moveAt && k <= moveAt + moves)
            {
                factories.keepMovedClips = k < moveAt + moves;
                if (factories.keepMovedClips)
                {
                    song.playlist.edit()[0].start = 4 * ppq + c.ticks * (k - moveAt + 1) / moves;
                    song.playlist.edit()[0].track = c.track * (k - moveAt + 1) / moves;
                }
                auto st = RackState::build (song, current.get(), 44100.0, factories);
                kept.push_back (std::move (current));
                current = std::move (st);
            }
            plain.process (current.get(), true, k * block * tps, block, l.data(), r.data());
            out.insert (out.end(), l.begin(), l.end());
        }
        factories.keepMovedClips = false;
        const auto alone = RackState::build (song, nullptr, 44100.0, factories);
        for (int k = 0; k < blocks; ++k)
        {
            fresh.process (alone.get(), true, k * block * tps, block, l.data(), r.data());
            want.insert (want.end(), l.begin(), l.end());
        }
        auto worst = 0.0f;
        for (std::size_t i = (std::size_t) (moveAt + moves) * block + 11025; i < out.size(); ++i) // (0.25 s after the release)
            worst = std::max (worst, std::abs (out[i] - want[i]));
        if (worst > 0.01f)
            std::printf ("  dragged %s: up to %.3f away from the clip played from its place\n", c.name, worst);
        CHECK (worst <= 0.01f);
    }
}
