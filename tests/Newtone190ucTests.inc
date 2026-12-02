// Round 190uc (issue #372, Newtone at 48 kHz with 1024-sample buffers): the paths that turn Newtone's edited sample
// into sound at another rate or in other block sizes. The app-side check (--round190uctest) plays the editor's preview,
// Send to Playlist and slave playback through a stand-in device; these are the core parts.

namespace newtone190uc
{
std::shared_ptr<lynx::SampleData> tone (double rate, double seconds, double hz)
{
    auto s = std::make_shared<lynx::SampleData>();
    s->sampleRate = rate;
    const auto n = (std::size_t) (rate * seconds);
    s->left.resize (n);
    double phase = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        s->left[i] = (float) (0.4 * std::cos (phase) + 0.1 * std::cos (3.0 * phase));
        phase += 6.283185307179586 * hz / rate;
    }
    return s;
}

// the slave engine (core/NewtoneFx.cpp Engine) playing `source` from the song's start on a device at `rate`, in blocks
// of `block` samples, as the mixer calls it (the song position at each block's start)
std::vector<float> slavePlay (const std::shared_ptr<lynx::SampleData>& source, double rate, int block, std::size_t total)
{
    auto fx = lynx::newtonefx::make (source);
    fx->prepare (rate);
    lynx::EffectParams on {};
    on[0] = 1.0f;
    const double bpm = 140.0;
    const auto tps = lynx::ticksPerSample (bpm, rate);
    std::vector<float> out;
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    for (std::size_t done = 0; done < total; done += (std::size_t) block)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        fx->setSongPosition ((double) done * tps);
        fx->setPlaying (true);
        fx->process (l.data(), r.data(), block, on, bpm);
        out.insert (out.end(), l.begin(), l.end());
    }
    out.resize (total);
    return out;
}

double frequency (const std::vector<float>& x, double rate)
{
    double first = -1.0, last = -1.0;
    int crossings = 0;
    for (std::size_t i = x.size() / 4; i + 1 < x.size() * 3 / 4; ++i)
        if (x[i] <= 0.0f && x[i + 1] > 0.0f)
        {
            const auto at = (double) i + x[i] / (double) (x[i] - x[i + 1]);
            if (first < 0.0)
                first = at;
            last = at;
            ++crossings;
        }
    return crossings > 1 ? rate * (crossings - 1) / (last - first) : 0.0;
}

float maxJump (const std::vector<float>& x, std::size_t to)
{
    float m = 0.0f;
    for (std::size_t i = 1; i < std::min (to, x.size()); ++i)
        m = std::max (m, std::abs (x[i] - x[i - 1]));
    return m;
}
} // namespace newtone190uc

TEST (newtone190uc_slave_resample_any_block)
{
    // a 44.1 kHz (and a 96 kHz) source on 48 / 44.1 / 96 kHz devices: the same samples whatever the block size
    // (64 ... 2048), at the source's pitch, its length scaled by the rates, and no step larger than the source's own
    for (const auto fileRate : { 44100.0, 48000.0, 96000.0 })
        for (const auto rate : { 44100.0, 48000.0, 96000.0 })
        {
            const auto source = newtone190uc::tone (fileRate, 0.5, 220.0);
            const auto expectFrames = (std::size_t) std::ceil ((double) source->frames() * rate / fileRate);
            const auto total = expectFrames + 4096;
            const auto reference = newtone190uc::slavePlay (source, rate, 1, total);
            bool same = true;
            for (const auto block : { 64, 256, 512, 1024, 2048 })
                same = same && newtone190uc::slavePlay (source, rate, block, total) == reference;
            CHECK (same);
            std::size_t end = reference.size();
            while (end > 0 && reference[end - 1] == 0.0f)
                --end;
            CHECK (end + 1 >= expectFrames && end <= expectFrames + 1);
            CHECK (std::abs (newtone190uc::frequency (reference, rate) - 220.0) < 0.5);
            // (a linear read: a step at most the source's largest step × the rate ratio, + rounding)
            const std::vector<float> src (source->left.begin(), source->left.end());
            const auto ratio = std::max (1.0, fileRate / rate);
            CHECK (newtone190uc::maxJump (reference, end) <= newtone190uc::maxJump (src, src.size()) * (float) ratio + 1.0e-5f);
        }
}

TEST (newtone190uc_rendered_keeps_rate_and_length)
{
    // the editor's render (renderedSource with LYNX's notes, Center 100 %) keeps the source's rate and length at
    // 44.1 / 48 / 96 kHz, and lands on the semitone; Send to Playlist's WAV (regionsDocument + encodeWav) keeps them too
    for (const auto fileRate : { 44100.0, 48000.0, 96000.0 })
    {
        const auto source = newtone190uc::tone (fileRate, 1.0, 220.0 * std::pow (2.0, 0.3 / 12.0));
        auto track = lynx::newtonefx::analyseNewSlot (*source);
        lynx::newtonefx::applyCentre (track, 1.0);
        CHECK (std::abs (track.centre - 1.0) < 1.0e-12); // (no list: the track keeps the knob's value)
        const auto edited = lynx::newtonefx::renderedSource (source, lynx::newtonefx::writeNative (track));
        CHECK (edited != nullptr && edited != source);
        if (edited == nullptr || edited == source)
            continue;
        CHECK (edited->sampleRate == fileRate && edited->frames() == source->frames());
        const std::vector<float> l (edited->leftData(), edited->leftData() + edited->frames());
        CHECK (std::abs (newtone190uc::frequency (l, fileRate) - 220.0) < 1.0);
        const auto bytes = lynx::audioedit::encodeWav (lynx::newtonefx::regionsDocument (*edited, track, true));
        lynx::audioedit::Document back;
        CHECK (lynx::audioedit::decodeWav (bytes.data(), bytes.size(), back));
        CHECK (back.audio.sampleRate == fileRate && back.audio.frames() == (std::int64_t) edited->frames());
        float err = 0.0f;
        if (! back.audio.channels.empty())
            for (std::size_t i = 0; i < l.size(); ++i)
                err = std::max (err, std::abs (back.audio.channels[0][i] - l[i]));
        CHECK (err <= 1.0f / 8388607.0f + 1.0e-9f); // (24-bit)
    }
}

TEST (newtone190uc_knob_values_with_and_without_a_list)
{
    // the knobs' values live in the track only for "every note" (an empty list): what the editor passes when no note is
    // selected (it passed every note's index, so the knob never moved: issue #372)
    const auto source = newtone190uc::tone (48000.0, 1.0, 220.0);
    auto track = lynx::newtonefx::analyseNewSlot (*source);
    lynx::newtonefx::applyVariation (track, 0.4);
    lynx::newtonefx::applyTransition (track, 0.6);
    CHECK (std::abs (track.variation - 0.4) < 1.0e-12 && std::abs (track.transition - 0.6) < 1.0e-12);
    std::vector<int> all;
    for (int k = 0; k < (int) track.pitches.size(); ++k)
        all.push_back (k);
    lynx::newtonefx::applyVariation (track, 1.5, all);
    CHECK (std::abs (track.variation - 0.4) < 1.0e-12); // (a list: the notes change, the track's knob does not)
    const auto parsed = lynx::newtonefx::parseNative (lynx::newtonefx::writeNative (track));
    CHECK (parsed.has_value() && std::abs (parsed->variation - 0.4) < 1.0e-6 && std::abs (parsed->transition - 0.6) < 1.0e-6);
}
