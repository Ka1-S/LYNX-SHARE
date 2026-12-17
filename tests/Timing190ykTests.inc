// Round 190yk (0.1.35 batch B15, engine timing and the DSP pipeline): engine revision 16 (ChannelDef::engineRev).
// - A Sampler voice past its sample's end (E-resampling fdf291): FL keeps reading with the taps clamped to the last
//   frame (the last raw frame, the same for every key) under its 441-entry end fade; LYNX held the last output value
//   (an interpolated one, different per key: FL /R of sampler-mt2, key 72 0.64 x FL's tail).
// - An audio clip's sharp end (E-fades 12a230): FL ends the clip's region as it ends a sample, the last frame held under
//   the same end fade (FL /R of a 1 kHz clip cut mid-wave, declick mode 0: -2318 held, gone after 10 ms); LYNX cut to 0.

namespace t190yk
{
constexpr double rate = 48000.0;

// `seconds` of 0.3 + 0.2 sin (440 Hz): its last frame is far from 0
inline std::shared_ptr<lynx::SampleData> offsetSine (double seconds)
{
    auto d = std::make_shared<lynx::SampleData>();
    d->sampleRate = rate;
    d->left.resize ((std::size_t) (seconds * rate));
    for (std::size_t i = 0; i < d->left.size(); ++i)
        d->left[i] = 0.3f + 0.2f * (float) std::sin (6.283185307179586 * 440.0 * (double) i / rate);
    d->right = d->left;
    return d;
}

inline std::vector<float> render (const lynx::Song& s, std::shared_ptr<lynx::SampleData> data, double seconds, double at = rate)
{
    auto state = lynx::RackState::build (s, nullptr, at, [data] (const std::string&) -> std::shared_ptr<const lynx::SampleData> { return data; });
    lynx::RackRenderer rr;
    rr.prepare (at, 480);
    const auto total = (int) (seconds * at);
    std::vector<float> l ((std::size_t) total), r ((std::size_t) total);
    double tick = 0.0;
    const auto tps = lynx::ticksPerSample (s.bpm, at);
    for (int pos = 0; pos < total; pos += 480)
    {
        const auto n = std::min (480, total - pos);
        rr.process (state.get(), true, tick, n, l.data() + pos, r.data() + pos);
        tick += n * tps;
    }
    return l;
}

inline lynx::Song baseSong (const lynx::ChannelDef& c)
{
    auto s = lynx::Song::makeDefault();
    s.bpm = 120.0;
    s.mode = lynx::PlayMode::song;
    s.channels = { c };
    s.mixer[0].effects.clear(); // (the template's Master limiter looks 1.5 ms ahead: these compare the voices' own timing)
    return s;
}

// a Sampler with FL's native voice (as the .flp import stores it) playing `notes` (beat, beats, key) from one pattern clip
// per start (beats), each `clipBeats` long
inline lynx::Song samplerSong (const std::vector<std::array<double, 3>>& notes, int rev, const std::vector<double>& starts = { 0.0 }, double clipBeats = 16.0)
{
    lynx::ChannelDef c;
    c.instrument = lynx::InstrumentKind::sampler;
    c.name = "Sine";
    c.samplePath = "sine";
    c.engineRev = rev;
    const auto defaults = lynx::flvp::defaultSnapshot();
    c.sampler.flChannel.assign (90, 0);
    std::memcpy (c.sampler.flChannel.data(), defaults.data(), 85 * 4);
    std::memcpy (&c.sampler.flChannel[85], defaults.data() + 0x15c, 4);
    std::memcpy (&c.sampler.flChannel[86], defaults.data() + 0x160, 4);
    std::memcpy (&c.sampler.flChannel[87], defaults.data() + 0x168, 4);
    c.sampler.flChannel[88] = 96;
    auto s = baseSong (c);
    lynx::Pattern p;
    for (const auto& [beat, beats, key] : notes)
    {
        lynx::Note n;
        n.start = (std::int64_t) std::llround (beat * lynx::ppq);
        n.length = std::max<std::int64_t> (1, (std::int64_t) std::llround (beats * lynx::ppq));
        n.key = (int) key;
        n.velocity = 0.78f;
        p.notes.push_back (n);
    }
    p.sortNotes();
    p.lengthTicks = (std::int64_t) std::llround (clipBeats * lynx::ppq);
    s.patterns = { p };
    s.playlist.clear();
    for (const auto start : starts)
    {
        lynx::Clip clip;
        clip.kind = lynx::ClipKind::pattern;
        clip.pattern = 0;
        clip.start = (std::int64_t) std::llround (start * lynx::ppq);
        clip.length = p.lengthTicks;
        s.playlist.push_back (clip);
    }
    return s;
}

inline lynx::Song samplerSong (int key, int rev) { return samplerSong ({ { 0.0, 2.0, (double) key } }, rev); }

// the 190wu audit's click (44.1 kHz, 50 ms: one sample of 0.9, then silence)
inline std::shared_ptr<lynx::SampleData> click()
{
    auto d = std::make_shared<lynx::SampleData>();
    d->sampleRate = 44100.0;
    d->left.assign (2205, 0.0f);
    d->left[0] = 0.9f;
    d->right = d->left;
    return d;
}

// the samples where a click starts (over a tenth of the loudest one, 20 ms after the previous)
inline std::vector<long> onsets (const std::vector<float>& x)
{
    float top = 0.0f;
    for (const auto v : x)
        top = std::max (top, std::abs (v));
    std::vector<long> out;
    for (long i = 0; i < (long) x.size(); ++i)
        if (std::abs (x[(std::size_t) i]) > 0.1f * top && (out.empty() || i - out.back() > 882))
            out.push_back (i);
    return out;
}

// an audio clip channel (declick mode 0) whose clip plays the first beat (0.5 s) of a 2 s sample
inline lynx::Song clipSong (int rev)
{
    lynx::ChannelDef c;
    c.instrument = lynx::InstrumentKind::audioClip;
    c.name = "Clip";
    c.samplePath = "sine";
    c.volume = lynx::audioClipUnityVolume;
    c.engineRev = rev;
    auto s = baseSong (c);
    lynx::Clip clip;
    clip.kind = lynx::ClipKind::audio;
    clip.channel = 0;
    clip.length = lynx::ppq;
    auto later = clip; // (a second clip at beat 8: the song does not wrap to its start within the render)
    later.start = 8 * lynx::ppq;
    s.playlist = { clip, later };
    return s;
}

// the index of the end fade's first sample: the last sample that is not 0, minus the table's 440 more
inline long fadeStart (const std::vector<float>& x)
{
    long last = -1;
    for (long i = 0; i < (long) x.size(); ++i)
        if (x[(std::size_t) i] != 0.0f)
            last = i;
    return last - 440;
}
} // namespace t190yk

TEST (timing190yk_sampler_end_reads_the_last_frame_for_every_key)
{
    using namespace lynx;
    const auto data = t190yk::offsetSine (0.1);
    const auto& table = flvp::endTable();
    // revision 16: past the end every key plays the same tail (the last raw frame under the end fade)
    const auto at60 = t190yk::render (t190yk::samplerSong (60, 16), data, 0.5);
    const auto at72 = t190yk::render (t190yk::samplerSong (72, 16), data, 0.5);
    const auto e60 = t190yk::fadeStart (at60), e72 = t190yk::fadeStart (at72);
    CHECK (e60 > 4000 && e72 > 2000 && e72 < e60);
    double worst = 0.0;
    for (long k = 32; k < 400; ++k)
        worst = std::max (worst, (double) std::abs (at60[(std::size_t) (e60 + k)] - at72[(std::size_t) (e72 + k)]));
    CHECK (worst < 6.0e-5); // (the kernel's DC gain at each key's last phase: 2e-5 apart)
    // ... the end fade of one value
    const auto held = at60[(std::size_t) (e60 + 32)] / table[32];
    CHECK (std::abs (held) > 0.05f);
    for (long k = 32; k < 400; k += 17)
        CHECK (std::abs (at60[(std::size_t) (e60 + k)] - held * table[(std::size_t) k]) < 1.0e-5f);
    // revision 14 (saved projects): the last OUTPUT value held, a different one at key 72
    const auto old60 = t190yk::render (t190yk::samplerSong (60, 14), data, 0.5);
    const auto old72 = t190yk::render (t190yk::samplerSong (72, 14), data, 0.5);
    const auto o60 = t190yk::fadeStart (old60), o72 = t190yk::fadeStart (old72);
    CHECK (std::abs (old60[(std::size_t) (o60 + 64)] - old72[(std::size_t) (o72 + 64)]) > 1.0e-4f);
    // (the sound before the end is the same)
    for (long i = 0; i < e60 - 64; i += 97)
        CHECK (at60[(std::size_t) i] == old60[(std::size_t) i]);
}

TEST (timing190yk_clip_sharp_end_holds_the_last_frame)
{
    using namespace lynx;
    const auto data = t190yk::offsetSine (2.0);
    const auto& table = flvp::endTable();
    const auto now = t190yk::render (t190yk::clipSong (16), data, 1.0);
    const auto before = t190yk::render (t190yk::clipSong (14), data, 1.0);
    const auto end = (std::size_t) (0.5 * t190yk::rate); // the clip's end
    // revision 14: silent from the clip's end
    CHECK (before[end - 1] != 0.0f);
    for (std::size_t i = end; i < before.size(); ++i)
        CHECK (before[i] == 0.0f);
    // revision 16: the last frame held under FL's end fade, then silent
    CHECK (t190yk::fadeStart (now) == (long) end);
    const auto last = now[end - 1];
    CHECK (std::abs (last) > 0.05f);
    for (std::size_t k = 0; k < table.size(); ++k)
        CHECK (std::abs (now[end + k] - last * table[k]) < 1.0e-6f);
    for (std::size_t i = end + table.size(); i < now.size(); ++i)
        CHECK (now[i] == 0.0f);
    for (std::size_t i = 0; i < end; ++i)
        CHECK (now[i] == before[i]);
}

// E-noteTiming ed1a01: onsets against FL's /R renders (FL 2026, 44.1 kHz, the 190wu audit's clicks / clicks-swing /
// clicks-starts projects: /mnt/e/lynx-work/audit035/evidence/E/E-noteTiming/timing-fl-*.json "found"). FL rounds a swung
// 16th (6890.625) and an off-grid clip start (16.625 beats = 366581.25) to the nearest sample; LYNX plays the same samples.
// (Tempo ramps and steps: round 190xg's tempo190xg_* tests, FL's own sample numbers of Thief's tempo clip.)
TEST (timing190yk_onsets_match_fls_render)
{
    using namespace lynx;
    const auto data = t190yk::click();
    // a click on every beat, 16 beats at 120 BPM
    {
        std::vector<std::array<double, 3>> notes;
        for (int b = 0; b < 16; ++b)
            notes.push_back ({ (double) b, 0.25, 60.0 });
        const auto got = t190yk::onsets (t190yk::render (t190yk::samplerSong (notes, 16), data, 8.0, 44100.0));
        const std::vector<long> fl { 0, 22050, 44100, 66150, 88200, 110250, 132300, 154350, 176400, 198450, 220500, 242550, 264600, 286650, 308700, 330750 };
        CHECK (got == fl);
    }
    // 16ths with the song's swing at 50 %
    {
        std::vector<std::array<double, 3>> notes;
        for (int k = 0; k < 64; ++k)
            notes.push_back ({ k * 0.25, 0.125, 60.0 });
        auto song = t190yk::samplerSong (notes, 16);
        song.swing = 0.5f;
        const auto got = t190yk::onsets (t190yk::render (song, data, 8.0, 44100.0));
        const std::vector<long> fl { 0, 6891, 11025, 17916, 22050, 28941, 33075, 39966, 44100, 50991, 55125, 62016, 66150, 73041, 77175, 84066,
                                     88200, 95091, 99225, 106116, 110250, 117141, 121275, 128166, 132300, 139191, 143325, 150216, 154350, 161241,
                                     165375, 172266, 176400, 183291, 187425, 194316, 198450, 205341, 209475, 216366, 220500, 227391, 231525, 238416,
                                     242550, 249441, 253575, 260466, 264600, 271491, 275625, 282516, 286650, 293541, 297675, 304566, 308700, 315591,
                                     319725, 326616, 330750, 337641, 341775, 348666 };
        CHECK (got == fl);
        if (got != fl)
            for (std::size_t i = 0; i < std::min (got.size(), fl.size()); ++i)
                if (got[i] != fl[i])
                    std::printf ("  swing onset %zu: %ld, FL %ld\n", i, got[i], fl[i]);
    }
    // the same 16 clicks from clips starting off the grid (FL ticks 0, 1596, 3236 at PPQ 96)
    {
        std::vector<std::array<double, 3>> notes;
        for (int b = 0; b < 16; ++b)
            notes.push_back ({ (double) b, 0.25, 60.0 });
        // (24.8 s: the song ends at 49.7 beats and would wrap)
        const auto got = t190yk::onsets (t190yk::render (t190yk::samplerSong (notes, 16, { 0.0, 1596.0 / 96.0, 3236.0 / 96.0 }), data, 24.8, 44100.0));
        const std::vector<long> fl { 0, 22050, 44100, 66150, 88200, 110250, 132300, 154350, 176400, 198450, 220500, 242550, 264600, 286650, 308700,
                                     330750, 366581, 388631, 410681, 432731, 454781, 476831, 498881, 520931, 542981, 565031, 587081, 609131, 631181,
                                     653231, 675281, 697331, 743269, 765319, 787369, 809419, 831469, 853519, 875569, 897619, 919669, 941719, 963769,
                                     985819, 1007869, 1029919, 1051969, 1074019 };
        CHECK (got == fl);
        if (got != fl)
            for (std::size_t i = 0; i < std::min (got.size(), fl.size()); ++i)
                if (got[i] != fl[i])
                    std::printf ("  clip start onset %zu: %ld, FL %ld\n", i, got[i], fl[i]);
    }
}

// E-pdc 7bf33e: FL's PDC around Vintage Phaser, Pitch Shifter and Emphasis (FL /R renders of a burst through the effect
// on insert 1 and dry on insert 2, flpgen190yk pdc-*: the wet burst after the dry one by 4 / 4 / 7 samples). LYNX's
// Pitch Shifter and Emphasis renders null against FL's (-85 / -52 dB: the same residues, so their reports are FL's);
// Vintage Phaser's output is FL's 44 samples later (-62 dB null): FL reports its up-sampler's 44 samples, revision 16 too.
TEST (timing190yk_vintage_phaser_reports_fls_latency)
{
    using namespace lynx;
    auto slot = makeEffectSlot (EffectKind::vintagePhaser);
    CHECK (slot.engineRev >= 16);
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
    {
        auto now = makeEffect (slot);
        now->prepare (rate);
        CHECK (now->latencySamples() == 44);
        // the burst's first sound comes 48 samples in, 4 after the report (as FL's: dry + 4)
        std::vector<float> l (4096, 0.0f), r (4096, 0.0f);
        for (int i = 0; i < 64; ++i)
            l[(std::size_t) i] = r[(std::size_t) i] = (float) (0.8 * std::sin (3.141592653589793 * i / 64.0) * std::sin (6.283185307179586 * 2000.0 * i / rate));
        now->process (l.data(), r.data(), 4096, slot.params, 120.0);
        float top = 0.0f;
        for (const auto v : l)
            top = std::max (top, std::abs (v));
        int first = 0;
        while (first < 4096 && std::abs (l[(std::size_t) first]) <= 0.01f * top)
            ++first;
        if (rate == 44100.0)
            CHECK (first - now->latencySamples() >= 0 && first - now->latencySamples() <= 8);
    }
    auto old = slot;
    old.engineRev = 9; // (a project saved before: no report, as before)
    auto before = makeEffect (old);
    before->prepare (44100.0);
    CHECK (before->latencySamples() == 0);
}

// E-fades 12a230: clip fades and an automatic crossfade against FL's /R render (flpgen190yk fades: a 1 kHz sine of 0.5
// in 16 bits on an audio clip channel at volume 0.78, 120 BPM, 44.1 kHz; clips of 2 beats at beats 0 / 3 / 6 with
// half-beat fades of tension -0.5 / 0 / +0.5, and two 4-beat clips at beats 10 / 13 crossfading over beat 13). FL's
// samples (16-bit) at points inside the fades; LYNX's export of the .flp matches them within 1 LSB.
TEST (timing190yk_clip_fades_match_fls_render)
{
    using namespace lynx;
    auto data = std::make_shared<SampleData>();
    data->sampleRate = 44100.0;
    data->left.resize (4 * 44100);
    for (std::size_t i = 0; i < data->left.size(); ++i)
        data->left[i] = (float) std::lround (0.5 * std::sin (6.283185307179586 * 1000.0 * (double) i / 44100.0) * 32767.0) / 32768.0f;
    data->right = data->left;
    auto s = Song::makeDefault();
    s.bpm = 120.0;
    s.mode = PlayMode::song;
    s.mixer = Song::defaultMixer (2);
    s.autoCrossfades = true;
    ChannelDef c;
    c.instrument = InstrumentKind::audioClip;
    c.name = "Sine clip";
    c.samplePath = "sine";
    c.volume = 0.78f;
    c.mixerTrack = 1;
    s.channels = { c };
    s.patterns.clear();
    s.playlist.clear();
    const float tensions[] = { -0.5f, 0.0f, 0.5f };
    for (int k = 0; k < 3; ++k)
    {
        Clip clip;
        clip.kind = ClipKind::audio;
        clip.channel = 0;
        clip.track = 0;
        clip.start = 3 * k * ppq;
        clip.length = 2 * ppq;
        clip.fadeIn = clip.fadeOut = ppq / 2;
        clip.fadeInTension = clip.fadeOutTension = tensions[k];
        s.playlist.push_back (clip);
    }
    for (int k = 0; k < 2; ++k)
    {
        Clip clip;
        clip.kind = ClipKind::audio;
        clip.channel = 0;
        clip.track = 1;
        clip.start = (10 + 3 * k) * ppq;
        clip.length = 4 * ppq;
        s.playlist.push_back (clip);
    }
    clipops::updateCrossfades (s.playlist, true);
    const auto out = t190yk::render (s, data, 7.0, 44100.0);
    const std::vector<int> at { 1103, 3308, 5513, 7718, 9923, 20000, 34178, 38588, 42998, 67253, 69458, 71663, 73868, 76073, 86150, 100328,
                                104738, 109148, 133403, 135608, 137813, 140018, 142223, 152300, 166478, 170888, 175298, 287753, 292163, 296573 };
    const std::vector<int> fl { 23, 203, 523, 882, 1127, -1510, 1127, 522, 23, 29, 240, 581, 923, 1133, -1510, 1133,
                                581, 28, 34, 280, 640, 959, 1139, -1510, 1139, 639, 34, 1162, 1162, 1162 };
    int off = 0;
    for (std::size_t i = 0; i < at.size(); ++i)
    {
        const auto v = (int) std::lround (out[(std::size_t) at[i]] * 32768.0f);
        if (std::abs (v - fl[i]) > 2)
        {
            ++off;
            std::printf ("  fade sample %d: %d, FL %d\n", at[i], v, fl[i]);
        }
    }
    CHECK (off == 0);
}

// E-fades 12a230, revision 16: where and how an audio clip starts inside its sample (FL /R renders flpgen190yk
// clipstart / clipoffs). In declick modes 1 / 2 a clip from the sample's first frame starts at full level (no 4 ms
// transient: FL's first sample is the source's), a clip that starts inside the sample takes it; a start between two
// frames by exactly half goes to the even one (FL: 125 ms at 44.1 kHz = frame 5512.5 plays from 5512).
TEST (timing190yk_clip_start_attack_and_frame)
{
    using namespace lynx;
    // a ramp: frame i holds 0.25 + i / 400000 (its read frame is readable from two output samples)
    auto ramp = std::make_shared<SampleData>();
    ramp->sampleRate = 44100.0;
    ramp->left.resize (44100);
    for (std::size_t i = 0; i < ramp->left.size(); ++i)
        ramp->left[i] = 0.25f + (float) i / 400000.0f;
    ramp->right = ramp->left;
    const auto song = [] (int rev, int mode, std::int64_t offset) {
        auto s = Song::makeDefault();
        s.bpm = 120.0;
        s.mode = PlayMode::song;
        s.mixer[0].effects.clear();
        ChannelDef c;
        c.instrument = InstrumentKind::audioClip;
        c.samplePath = "ramp";
        c.volume = audioClipUnityVolume;
        c.engineRev = rev;
        c.sampler.declickMode = mode;
        s.channels = { c };
        s.patterns.clear();
        Clip clip;
        clip.kind = ClipKind::audio;
        clip.channel = 0;
        clip.offset = offset;
        clip.length = ppq;
        s.playlist = { clip };
        return s;
    };
    for (const int mode : { 1, 2 })
    {
        const auto now = t190yk::render (song (16, mode, 0), ramp, 0.1, 44100.0);
        const auto before = t190yk::render (song (14, mode, 0), ramp, 0.1, 44100.0);
        const auto inside = t190yk::render (song (16, mode, ppq / 4), ramp, 0.1, 44100.0);
        CHECK (now[0] > 0.9f * now[400]);             // (from frame 0: full level at once)
        CHECK (std::abs (before[0]) < 0.01f * before[400]); // (revision 14: the transient)
        CHECK (std::abs (inside[0]) < 0.01f * inside[400]); // (from inside: the transient, both revisions)
        for (int i = 200; i < 400; ++i)
            CHECK (std::abs (now[(std::size_t) i] - before[(std::size_t) i]) < 1.0e-6f);
    }
    // the start frame of a 240-tick (125 ms) offset, mode 0: 5512 (FL), 5513 before
    // (a plain ramp, frame i = i / 44100: output n = g (F + n) / 44100)
    auto line = std::make_shared<SampleData>();
    line->sampleRate = 44100.0;
    line->left.resize (44100);
    for (std::size_t i = 0; i < line->left.size(); ++i)
        line->left[i] = (float) ((double) i / 44100.0);
    line->right = line->left;
    const auto frameOf = [] (const std::vector<float>& x) {
        const auto slope = ((double) x[500] - (double) x[100]) / 400.0; // (one frame's step at the clip's gain)
        return (double) x[100] / slope - 100.0;
    };
    const auto tie16 = t190yk::render (song (16, 0, 240), line, 0.05, 44100.0);
    const auto tie14 = t190yk::render (song (14, 0, 240), line, 0.05, 44100.0);
    std::printf ("  clip start frame of 125 ms: %.3f (revision 16), %.3f (14)\n", frameOf (tie16), frameOf (tie14));
    CHECK (std::abs (frameOf (tie16) - 5512.0) < 0.05);
    CHECK (std::abs (frameOf (tie14) - 5513.0) < 0.05);
}
