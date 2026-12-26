// Round 192a: which of LYNX's own instruments end their voices on Instrument::cut(). It is a cut group's cut: the samplers and
// drums fade out in a few ms, most synths release their notes as on a note off, and that is how songs sound. So a real-time
// export, which starts from silence, gives a new instance to every instrument that still sounds after it
// (AudioEngine::startFromSilence); this test prints which those are, and holds the ones that must end to it.

namespace cleanstart192a
{
inline std::shared_ptr<const lynx::SampleData> tone()
{
    auto d = std::make_shared<lynx::SampleData>();
    d->sampleRate = 48000.0;
    d->left.resize (48000 * 4);
    for (std::size_t i = 0; i < d->left.size(); ++i)
        d->left[i] = 0.5f * (float) std::sin ((double) i * 0.0576);
    return d;
}
} // namespace cleanstart192a

TEST (cleanstart192a_what_a_cut_ends)
{
    using K = lynx::InstrumentKind;
    int heard = 0;
    for (int k = 0; k <= (int) K::lynxModel; ++k)
    {
        const auto kind = (K) k;
        if (kind == K::plugin || kind == K::patcher || kind == K::flkeys) // (the rack makes these elsewhere)
            continue;
        lynx::ChannelDef c;
        if (auto made = lynx::banks::defaultChannel (kind, {}))
            c = *made;
        c.instrument = kind;
        auto instrument = lynx::makeInstrument (kind, cleanstart192a::tone());
        if (instrument == nullptr)
            continue;
        instrument->prepare (48000.0);
        instrument->configure (c, 120.0);
        instrument->settleNew();
        const auto render = [&] (int blocks) {
            float last = 0.0f;
            for (int b = 0; b < blocks; ++b)
            {
                std::array<float, 480> l {}, r {};
                instrument->render (l.data(), r.data(), 480, 0.7f, 0.7f);
                last = 0.0f;
                for (std::size_t i = 0; i < l.size(); ++i)
                    last = std::max ({ last, std::abs (l[i]), std::abs (r[i]) });
            }
            return last;
        };
        instrument->noteOn (60, 0.8f);
        const auto before = render (kind == K::hat ? 2 : 10); // (a hat is over within 0.1 s)
        instrument->cut();
        const auto after = render (30); // (0.3 s, as startFromSilence waits)
        if (before < 1.0e-4f)
        {
            std::printf ("  kind %d: silent here (its default needs a file, or it makes no sound)\n", k);
            continue;
        }
        ++heard;
        if (after >= 1.0e-5f || ! instrument->idle())
            std::printf ("  kind %d: still sounds after its cut (%.1f dBFS, idle %d)\n", k, 20.0 * std::log10 (std::max (1.0e-10f, after)), (int) instrument->idle());
        if (kind == K::kick || kind == K::snare || kind == K::hat || kind == K::clap || kind == K::sampler || kind == K::audioClip)
            CHECK (after < 1.0e-5f && instrument->idle());
    }
    CHECK (heard >= 10);
}
