// Round 190yd (ledger B12): what LYNX and an ARA plugin tell each other besides the audio (core/AraContent.h): the song's
// key and Chord lane as ARA key signatures / sheet chords, the read back (notes into the Playlist, key, tempo), the shared
// undo's decisions (EditWatch) and "Stop editing" asking first. The host itself (engine/AraHost.cpp) runs these with
// Melodyne in --aratest's probe (LYNX_ARATEST_PROBE=1, the round's Windows sessions).

#include "core/AraContent.h"
#include "core/AudioToMidi.h"

TEST (ara190yd_circle_of_fifths)
{
    using namespace lynx::ara;
    CHECK (fifthsOf (0) == 0);   // C
    CHECK (fifthsOf (7) == 1);   // G
    CHECK (fifthsOf (5) == -1);  // F
    CHECK (fifthsOf (10) == -2); // Bb
    CHECK (fifthsOf (6) == 6);   // F#
    CHECK (fifthsOf (1) == -5);  // Db major
    CHECK (fifthsOf (1, true) == 7);  // C# minor
    CHECK (fifthsOf (9, true) == 3);  // A minor
    CHECK (fifthsOf (5, true) == -1); // F minor
    for (int pc = 0; pc < 12; ++pc)
    {
        CHECK (pitchClassOfFifths (fifthsOf (pc)) == pc);
        CHECK (pitchClassOfFifths (fifthsOf (pc, true)) == pc);
    }
}

TEST (ara190yd_key_signatures_from_the_song)
{
    using namespace lynx;
    Song s;
    CHECK (ara::keySignatures (s).empty()); // (no key anywhere: nothing offered)
    projectkey::set (s, projectkey::Key { 9, keyregions::minorScale() });
    auto keys = ara::keySignatures (s);
    CHECK (keys.size() == 1);
    if (! keys.empty())
    {
        CHECK (keys[0].root == 3 && keys[0].quarters == 0.0);
        // natural minor: {FF,00,FF,FF,00,FF,00,FF,FF,00,FF,00} (ARAInterface.h's example)
        const std::array<std::uint8_t, 12> minor { 0xFF, 0, 0xFF, 0xFF, 0, 0xFF, 0, 0xFF, 0xFF, 0, 0xFF, 0 };
        CHECK (keys[0].intervals == minor);
        const auto back = ara::projectKeyOf (keys[0]);
        CHECK (back && back->root == 9 && back->flScale == keyregions::minorScale());
    }
    // a key marker on the Playlist at bar 3: D major from 8 quarters on; a Default marker at bar 5 brings A minor back
    s.markers().push_back (keyregions::keyMarker (8 * ppq, { keyregions::State::key, projectkey::Key { 2, keyregions::majorScale() } }));
    auto deflt = keyregions::keyMarker (16 * ppq, { keyregions::State::key, projectkey::Key { 0, keyregions::majorScale() } });
    deflt.keyFlScale = keyregions::defaultScale;
    s.markers().push_back (deflt);
    keys = ara::keySignatures (s);
    CHECK (keys.size() == 3);
    if (keys.size() == 3)
    {
        CHECK (keys[1].quarters == 8.0 && keys[1].root == 2);
        CHECK (keys[2].quarters == 16.0 && keys[2].root == 3);
        const auto d = ara::projectKeyOf (keys[1]);
        CHECK (d && d->root == 2 && d->flScale == keyregions::majorScale());
    }
}

TEST (ara190yd_chord_lane_as_sheet_chords)
{
    using namespace lynx;
    Song s;
    CHECK (ara::sheetChords (s).empty());
    SongChord am; // Am, bar 1
    am.start = 0;
    am.length = 4 * ppq;
    am.root = 9;
    am.quality = 1;
    SongChord gb; // G/B, bar 3 (a bar of no chord before it)
    gb.start = 8 * ppq;
    gb.length = 4 * ppq;
    gb.root = 7;
    gb.bass = 11;
    s.chords() = { am, gb };
    const auto c = ara::sheetChords (s);
    CHECK (c.size() == 4); // Am, gap, G/B, end
    if (c.size() == 4)
    {
        CHECK (c[0].quarters == 0.0 && c[0].root == 3 && c[0].bass == 3);
        const std::array<std::uint8_t, 12> minor { 0xFF, 0, 0, 0xFF, 0, 0, 0, 0xFF, 0, 0, 0, 0 };
        CHECK (c[0].intervals == minor);
        CHECK (c[0].name == "Am");
        CHECK (c[1].quarters == 4.0 && (c[1].intervals == std::array<std::uint8_t, 12> {})); // (no chord)
        CHECK (c[2].quarters == 8.0 && c[2].root == 1 && c[2].bass == 5); // G, bass B
        CHECK (c[2].name == "G/B");
        CHECK (c[3].quarters == 12.0 && (c[3].intervals == std::array<std::uint8_t, 12> {}));
    }
}

TEST (ara190yd_read_back_into_the_song)
{
    using namespace lynx;
    // source notes where a region plays them: a clip at 2 s playing the source from 1 s, 4 s long
    ara::Region r;
    r.playStart = 2.0;
    r.playDuration = 4.0;
    r.sourceStart = 1.0;
    r.sourceDuration = 4.0;
    ara::ReadNote inside { 1.5, 1.0, 60, 0.8f }, before { 0.2, 0.5, 62, 0.8f }, across { 4.5, 1.0, 64, 0.8f };
    CHECK (ara::toTimeline (r, inside) && std::abs (inside.start - 2.5) < 1e-9 && std::abs (inside.length - 1.0) < 1e-9);
    CHECK (! ara::toTimeline (r, before));
    CHECK (ara::toTimeline (r, across) && std::abs (across.start - 5.5) < 1e-9 && std::abs (across.length - 0.5) < 1e-9);
    // a stretched region (2x): times scale
    r.playDuration = 8.0;
    ara::ReadNote n { 2.0, 1.0, 60, 0.5f };
    CHECK (ara::toTimeline (r, n) && std::abs (n.start - 4.0) < 1e-9 && std::abs (n.length - 2.0) < 1e-9);

    // the plugin's tempo: 0 s = 0 q, 2 s = 4 q -> 120 BPM; none -> 0
    CHECK (std::abs (ara::bpmOf ({ { 0.0, 0.0 }, { 2.0, 4.0 } }) - 120.0) < 1e-9);
    CHECK (std::abs (ara::bpmOf ({ { 0.0, 0.0 }, { 1.0, 0.0 }, { 3.0, 3.0 } }) - 90.0) < 1e-9);
    CHECK (ara::bpmOf ({}) == 0.0);

    // notes (timeline seconds) into a new pattern under an audio clip at bar 2 (120 BPM: 2 s)
    Song s;
    s.bpm = 120.0;
    s.mode = PlayMode::song;
    ChannelDef audio;
    audio.instrument = InstrumentKind::audioClip;
    audio.samplePath = "vocal.wav";
    s.channels.push_back (audio);
    Clip c;
    c.kind = ClipKind::audio;
    c.channel = 0;
    c.track = 2;
    c.start = 4 * ppq;
    c.length = 8 * ppq;
    s.playlist.push_back (c);
    const auto map = ara::timeMap (s);
    const std::vector<a2m::Note> notes { { 2.5, 3.0, 64, 0.8f }, { 3.0, 3.5, 67, 0.6f } };
    a2m::Names names;
    names.pattern = names.channel = "Vocal - Melodyne notes";
    const auto p = a2m::addClipPatternAt (s, 0, a2m::Mode::melody, notes, [&map, &c] (double sec) { return map.ticksAt (sec) - (double) c.start; }, names);
    CHECK (p >= 0);
    if (p >= 0)
    {
        const auto& pat = s.patterns[(std::size_t) p];
        CHECK (pat.notes.size() == 2);
        if (pat.notes.size() == 2)
        {
            CHECK (pat.notes[0].key == 64 && pat.notes[0].start == ppq); // (0.5 s after the clip's start = a quarter)
            CHECK (pat.notes[1].key == 67 && pat.notes[1].start == 2 * ppq);
        }
        const auto& added = s.playlist.back();
        CHECK (added.kind == ClipKind::pattern && added.pattern == p && added.start == c.start && added.track == 3);
    }
}

TEST (ara190yd_shared_undo_edit_watch)
{
    using lynx::ara::EditWatch;
    using A = EditWatch::Act;
    EditWatch w;
    // while the plugin analyses: nothing; then the baseline once
    CHECK (w.poll (0, true, false, false, 0.0) == A::none);
    CHECK (w.poll (3, true, false, false, 100.0) == A::none); // (its analysis reports changes: not the user's)
    CHECK (w.poll (3, false, false, false, 200.0) == A::baseline);
    CHECK (w.poll (3, false, true, false, 300.0) == A::none);
    // the user edits in the open editor: one step once quiet for 450 ms with the mouse up
    CHECK (w.poll (4, false, true, true, 1000.0) == A::none);
    CHECK (w.poll (6, false, true, true, 1100.0) == A::none);  // (a note drag: more changes)
    CHECK (w.poll (6, false, true, true, 1700.0) == A::none);  // (mouse still down)
    CHECK (w.poll (6, false, true, false, 1400.0) == A::none); // (not quiet yet)
    CHECK (w.poll (6, false, true, false, 1600.0) == A::step);
    CHECK (w.poll (6, false, true, false, 2000.0) == A::none);
    // the host's own edit (a clip moved): the plugin's follow-up is absorbed, the song's archive refreshed, no step
    w.absorb (8);
    CHECK (w.poll (8, false, true, false, 2100.0) == A::baseline); // (the song's archive follows, no step)
    CHECK (w.poll (8, false, true, false, 2700.0) == A::none);
    // a change while the editor is closed (Melodyne's background work): a refresh, never a step
    CHECK (w.poll (9, false, false, false, 3000.0) == A::none);
    CHECK (w.poll (9, false, false, false, 3500.0) == A::baseline);
    CHECK (w.poll (9, false, false, false, 4000.0) == A::none);
}

TEST (ara190yd_stop_editing_compares_notes)
{
    using lynx::ara::ReadNote;
    const std::vector<ReadNote> a { { 0.5, 1.0, 60, 0.5f }, { 1.6, 0.4, 62, 0.5f } };
    auto b = a;
    CHECK (! lynx::ara::notesDiffer (a, b));
    b[1].pitch = 64; // (a note moved in the plugin)
    CHECK (lynx::ara::notesDiffer (a, b));
    b = a;
    b[0].start += 0.01; // (a note moved in time)
    CHECK (lynx::ara::notesDiffer (a, b));
    b = a;
    b.pop_back(); // (a note deleted)
    CHECK (lynx::ara::notesDiffer (a, b));
}

// Row 421: Newtone / Newtime in silence. A block where the slave engine would add nothing (stopped, slave off, no sample,
// before or past its sample) is skipped by the renderer after idleBlock() — the output must stay bit-identical to
// running every block, through jumps, stops, a rate the sample does not have and a block-size change
TEST (ara190yd_newtone_idle_blocks_bit_identical)
{
    for (const auto rate : { 44100.0, 48000.0 })
    {
        auto source = std::make_shared<lynx::SampleData>();
        source->sampleRate = 44100.0;
        for (int i = 0; i < 22050; ++i)
            source->left.push_back ((float) (0.4 * std::sin (0.0313 * i)));
        source->right = source->left;
        auto a = lynx::newtonefx::make (source), b = lynx::newtonefx::make (source);
        a->prepare (rate);
        b->prepare (rate);
        const double bpm = 128.0;
        const auto tps = lynx::ticksPerSample (bpm, rate);
        lynx::EffectParams on {};
        on[0] = 1.0f;
        std::vector<float> la (2048), ra (2048), lb (2048), rb (2048);
        double tick = -3000.0 * tps; // (a lead-in before the sample: the song starts before it)
        int skipped = 0, ran = 0;
        bool same = true;
        for (int blk = 0; blk < 600; ++blk)
        {
            const int n = blk < 300 ? 128 : 1000 + blk % 3; // (another block size later)
            const bool playing = ! (blk >= 120 && blk < 140); // (a stop)
            auto params = on;
            if (blk >= 200 && blk < 210)
                params[0] = 0.0f; // (slave off)
            if (blk == 160)
                tick = 5000.0 * tps; // (a jump back into the sample)
            if (blk == 400)
                tick = 1.0e6 * tps; // (far past its end)
            if (blk == 450)
                tick = 100.0 * tps;
            for (int k = 0; k < n; ++k)
                la[(std::size_t) k] = lb[(std::size_t) k] = ra[(std::size_t) k] = rb[(std::size_t) k] = 0.001f * (float) ((k * 7) % 13);
            a->setSongPosition (tick);
            a->setPlaying (playing);
            a->process (la.data(), ra.data(), n, params, bpm);
            b->setSongPosition (tick);
            b->setPlaying (playing);
            if (b->idleBlock (n, params, bpm))
                ++skipped;
            else
            {
                b->process (lb.data(), rb.data(), n, params, bpm);
                ++ran;
            }
            same = same && std::memcmp (la.data(), lb.data(), sizeof (float) * (std::size_t) n) == 0
                   && std::memcmp (ra.data(), rb.data(), sizeof (float) * (std::size_t) n) == 0;
            if (playing)
                tick += n * tps;
        }
        CHECK (same);
        CHECK (skipped > 300 && ran > 100);
    }
}

// B11b: Center's law. 0 (every project until now) is the proportional law bit for bit; 1 is Melodyne's, fitted to its
// exports (small detunes kept, large ones pulled to about L)
TEST (ara190yd_newtone_centre_law)
{
    using namespace lynx::newtonefx;
    for (const auto d : { -0.4, -0.13, 0.0, 0.07, 0.25, 0.49 })
        for (const auto a : { 0.0, 0.25, 0.5, 0.8, 1.0 })
            CHECK (centreResidual (d, a, 0) == (1.0 - a) * d);
    CHECK (centreResidual (0.3, 0.0, 1) == 0.3);
    CHECK (centreResidual (0.3, 1.0, 1) == 0.0);
    // Melodyne at 25 %: a 20 c detune kept (~0.98), at 50 %: a 20 c one ~16 c, a 40 c one ~21 c; at 75 %: ~10 c either way
    CHECK (std::abs (centreResidual (0.20, 0.25, 1) - 0.196) < 0.005);
    CHECK (std::abs (centreResidual (0.20, 0.50, 1) - 0.162) < 0.005);
    CHECK (std::abs (centreResidual (0.40, 0.50, 1) - 0.227) < 0.005);
    CHECK (std::abs (centreResidual (0.20, 0.75, 1) - 0.095) < 0.005);
    CHECK (std::abs (centreResidual (0.40, 0.75, 1) - 0.104) < 0.005);
    CHECK (centreResidual (-0.2, 0.5, 1) == -centreResidual (0.2, 0.5, 1));

    Track t;
    t.engine = 1;
    Note n;
    n.origStart = n.curStart = 0;
    n.origEnd = n.curEnd = 1000;
    n.origPitch = n.sungPitch = 60.3;
    t.pitches = { n };
    applyCentre (t, 0.5);
    CHECK (std::abs (t.pitches[0].shift - (-0.15)) < 1e-12);
    t.centreLaw = 1;
    applyCentre (t, 0.5);
    CHECK (std::abs (t.pitches[0].shift - (centreResidual (0.3, 0.5, 1) - 0.3)) < 1e-12);
}

// B11a + layout 6: Sibilant balance and the Center law are saved only when used (a track without them is written as
// before, byte for byte), read back, and make a note count as edited
TEST (ara190yd_newtone_layout6)
{
    using namespace lynx::newtonefx;
    Track t;
    t.engine = 1;
    t.frames = 4000;
    Note a, b;
    a.origStart = a.curStart = 0;
    a.origEnd = a.curEnd = 2000;
    b.origStart = b.curStart = 2000;
    b.origEnd = b.curEnd = 4000;
    a.origPitch = b.origPitch = 62.0;
    t.pitches = { a, b };
    const auto plain = writeNative (t);
    CHECK (nativeVersionOf (plain) == 4);
    CHECK (! t.pitches[0].edited (1.0));
    applySibilant (t, -0.5, { 1 });
    CHECK (t.pitches[1].sibilant == -0.5 && t.pitches[0].sibilant == 0.0);
    CHECK (t.pitches[1].edited (1.0) && t.edited);
    const auto six = writeNative (t);
    CHECK (nativeVersionOf (six) == 6);
    const auto back = parseNative (six);
    CHECK (back && back->pitches.size() == 2 && back->pitches[1].sibilant == -0.5 && back->centreLaw == 0);
    applySibilant (t, 0.0);
    CHECK (writeNative (t) == plain);
    t.centreLaw = 1;
    const auto law = parseNative (writeNative (t));
    CHECK (law && law->centreLaw == 1 && nativeVersionOf (writeNative (t)) == 6);
    // (the copy for an older release: layout 5 without them)
    CHECK (nativeVersionOf (writeNative (t, 5)) == 5 && parseNative (writeNative (t, 5)));
}

TEST (ara190yd_newtone_engine2_keeps_timbre)
{
    using namespace lynx;
    // a sung-like vowel: 57 (A3) with two formants (700 Hz and 2.4 kHz), a little vibrato, between silences
    SampleData s;
    s.sampleRate = 44100.0;
    const auto len = (std::size_t) (0.9 * s.sampleRate);
    s.left.assign (len, 0.0f);
    double phase = 0.0;
    for (auto i = (std::size_t) (0.15 * s.sampleRate); i < (std::size_t) (0.75 * s.sampleRate); ++i)
    {
        const auto t = (double) i / s.sampleRate;
        const auto f0 = 220.0 * std::exp2 (0.002 * std::sin (2.0 * 3.141592653589793 * 5.5 * t));
        phase += 2.0 * 3.141592653589793 * f0 / s.sampleRate;
        double v = 0.0;
        for (int h = 1; h * 220.0 < 8000.0; ++h)
        {
            const auto f = h * 220.0;
            const auto env = std::exp (-std::pow ((f - 700.0) / 300.0, 2.0)) + 0.5 * std::exp (-std::pow ((f - 2400.0) / 400.0, 2.0)) + 0.02;
            v += env * std::sin (h * phase) / h;
        }
        s.left[i] = (float) (0.3 * v * std::min (1.0, std::min ((t - 0.15) / 0.02, (0.75 - t) / 0.02)));
    }
    auto t = newtonefx::analyseNotes (s);
    int k = -1;
    for (std::size_t i = 0; i < t.pitches.size(); ++i)
        if (t.pitches[i].voiced() && t.pitches[i].origStart < (std::int64_t) (0.45 * s.sampleRate) && t.pitches[i].voicedEnd() > (std::int64_t) (0.45 * s.sampleRate))
            k = (int) i;
    CHECK (k >= 0);
    if (k < 0)
        return;
    t.pitches[(std::size_t) k].shift = 2.0;
    t.edited = true;
    t.engine = 1;
    const auto one = newtonefx::renderEdits (s, t);
    t.engine = 2;
    const auto two = newtonefx::renderEdits (s, t);
    CHECK (one != nullptr && two != nullptr && one->frames() == two->frames());
    if (one == nullptr || two == nullptr)
        return;
    // the power over 1.8-3 kHz (the upper formant) against the source's over the held part, in dB
    auto band = [&] (const std::vector<float>& x) {
        const auto a = (std::size_t) (0.3 * s.sampleRate);
        const int n = 8192;
        double sum = 0.0;
        for (int b = (int) (1800.0 * n / s.sampleRate); b <= (int) (3000.0 * n / s.sampleRate); ++b)
        {
            double re = 0.0, im = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const auto w = 0.5 - 0.5 * std::cos (2.0 * 3.141592653589793 * i / n);
                re += w * x[a + (std::size_t) i] * std::cos (2.0 * 3.141592653589793 * b * i / n);
                im -= w * x[a + (std::size_t) i] * std::sin (2.0 * 3.141592653589793 * b * i / n);
            }
            sum += re * re + im * im;
        }
        return 10.0 * std::log10 (sum + 1e-30);
    };
    const auto src = band (s.left), e1 = band (one->left), e2 = band (two->left);
    CHECK (std::abs (e2 - src) <= std::abs (e1 - src) + 0.1);
    // outside the edited note both revisions render the same, and nothing is boosted out of range
    double same = 0.0, peak = 0.0;
    for (std::size_t i = 0; i < two->left.size(); ++i)
    {
        peak = std::max (peak, (double) std::abs (two->left[i]));
        if (i < (std::size_t) t.pitches[(std::size_t) k].origStart - 4096)
            same = std::max (same, (double) std::abs (two->left[i] - one->left[i]));
    }
    CHECK (same < 1e-6 && peak < 1.0 && std::isfinite (peak));
    // a revision 1 project keeps revision 1 when it is saved and read back
    t.engine = 1;
    const auto back = newtonefx::parseNative (newtonefx::writeNative (t));
    CHECK (back && back->engine == 1);
    t.engine = 2;
    const auto back2 = newtonefx::parseNative (newtonefx::writeNative (t));
    CHECK (back2 && back2->engine == 2);
}

TEST (ara190yd_melody_of_a_solo_voice)
{
    using namespace lynx;
    // a line of harmonic tones: 60, 64, 64 again (a new attack: the level dips between the two), 67
    const double rate = 44100.0;
    std::vector<float> x ((std::size_t) (0.2 * rate), 0.0f);
    auto tone = [&] (double key, double seconds, std::vector<double> chord = {}) {
        if (chord.empty())
            chord = { key };
        const auto n = (std::size_t) (seconds * rate);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto t = (double) i / rate;
            double v = 0.0;
            for (const auto k : chord)
                for (int h = 1; h <= (chord.size() > 1 ? 1 : 5); ++h)
                    v += std::sin (2.0 * 3.141592653589793 * 440.0 * std::exp2 ((k - 69.0) / 12.0) * h * t) / h;
            x.push_back ((float) (0.3 * v * std::min (1.0, std::min (t / 0.02, (seconds - t) / 0.02))));
        }
    };
    tone (60, 0.5);
    tone (64, 0.5);
    tone (64, 0.5);
    tone (67, 0.6);
    x.resize (x.size() + (std::size_t) (0.2 * rate), 0.0f);
    const auto gate = a2m::voiceGateOf (x.data(), (std::int64_t) x.size(), rate);
    CHECK (gate.monophonic() && gate.voiced > 0.9 && gate.sounding > 0.9);
    const auto notes = a2m::voiceMelody (x.data(), (std::int64_t) x.size(), rate);
    CHECK (notes && notes->size() == 4);
    if (notes && notes->size() == 4)
    {
        const double starts[] = { 0.2, 0.7, 1.2, 1.7 };
        const int keys[] = { 60, 64, 64, 67 };
        for (std::size_t i = 0; i < 4; ++i)
            CHECK ((*notes)[i].key == keys[i] && std::abs ((*notes)[i].start - starts[i]) < 0.03 && (*notes)[i].velocity > 0.5f);
    }
    // the key range and the shortest note apply; bends follow the pitch (a steady tone: within 5 cents of the key)
    a2m::VoiceOptions o;
    o.minKey = 61;
    o.bends = true;
    const auto upper = a2m::voiceMelody (x.data(), (std::int64_t) x.size(), rate, o);
    CHECK (upper && upper->size() == 3 && upper->front().key == 64 && ! upper->front().bends.empty()
           && std::abs (upper->front().bends.front().cents) <= 5.0f);
    o = {};
    o.minSeconds = 0.55;
    const auto longest = a2m::voiceMelody (x.data(), (std::int64_t) x.size(), rate, o);
    CHECK (longest && longest->size() == 1 && longest->front().key == 67);
    // a chord of steady tones is periodic at a pitch below its notes that does not sound: not monophonic (the model's
    // melody decoder reads it)
    x.assign ((std::size_t) (0.1 * rate), 0.0f);
    tone (0, 1.5, { 60, 64, 67 });
    CHECK (! a2m::voiceGateOf (x.data(), (std::int64_t) x.size(), rate).monophonic());
    CHECK (! a2m::voiceMelody (x.data(), (std::int64_t) x.size(), rate));
    x.assign ((std::size_t) (0.1 * rate), 0.0f);
    tone (0, 1.5, { 60, 67 });
    CHECK (! a2m::voiceMelody (x.data(), (std::int64_t) x.size(), rate));
    CHECK (! a2m::voiceMelody (nullptr, 0, rate));
}
