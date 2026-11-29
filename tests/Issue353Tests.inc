// Issue #353: slide notes on Fruity Slicer jumped to a high pitch. A Slicer key picks the slice, which plays at the
// sample's own pitch; LYNX's slide took the slide note's key from C5 (as for a Sampler note), so a slice on E5 slid to G5
// went up 7 semitones instead of 3. FL 2026's renders of its own Fruity Slicer render test with slide notes
// (/mnt/e/lynx-work/audioedit_190st/slicer: 64 -> 67 reads +3.00 st, 62 -> 74 +12.00 st, 65 -> 62 -3.02 st) bend the
// slice by the slide's interval from the note's own key, as Slicex does (round 190hg).

namespace issue353
{
// a ramp over four slices of 11025 frames: the read speed is the step between two output samples
std::shared_ptr<const lynx::SampleData> ramp()
{
    auto d = std::make_shared<lynx::SampleData>();
    d->sampleRate = 44100.0;
    for (int i = 0; i < 4 * 11025; ++i)
        d->left.push_back ((float) i / (4.0f * 11025.0f));
    d->right = d->left;
    return d;
}

// the read speed after a slide from `key` to `to` (+ `cents`), relative to the note's own speed
double speedAfterSlide (lynx::Instrument& instrument, int key, int to, float cents = 0.0f)
{
    std::vector<float> l (1000, 0.0f), r (1000, 0.0f);
    instrument.noteOn (key, 0.78125f);
    instrument.render (l.data(), r.data(), 600, 1.0f, 1.0f);
    // (the mean slope over 300 samples: the resampler's interpolation ripples about 1 % from one sample to the next on a ramp)
    const auto before = ((double) l[599] - (double) l[299]) / 300.0;
    instrument.slideTo (to, cents, 100.0f);
    std::fill (l.begin(), l.end(), 0.0f);
    std::fill (r.begin(), r.end(), 0.0f);
    instrument.render (l.data(), r.data(), 600, 1.0f, 1.0f);
    const auto after = ((double) l[599] - (double) l[299]) / 300.0;
    instrument.noteOff (key);
    std::vector<float> tail (44100, 0.0f), tail2 (44100, 0.0f);
    for (int at = 0; at < 44100; at += 512)
        instrument.render (tail.data() + at, tail2.data() + at, std::min (512, 44100 - at), 1.0f, 1.0f);
    return before != 0.0 ? after / before : 0.0;
}

bool near (double ratio, double semitones)
{
    const auto ok = std::abs (ratio / std::exp2 (semitones / 12.0) - 1.0) < 0.004;
    if (! ok)
        std::printf ("  issue353: ratio %.5f = %.3f st, expected %.3f\n", ratio, 12.0 * std::log2 (std::max (1.0e-9, ratio)), semitones);
    return ok;
}
} // namespace issue353

TEST (issue353_slicer_slide_bends_the_slice_by_the_interval)
{
    using namespace lynx;
    auto state = issue160::fourSlices();
    RackState::Factories f;
    f.samples = [] (const std::string&) { return issue353::ramp(); };
    auto rack = RackState::build (issue160::song (state, 0.78f), nullptr, 44100.0, f);
    CHECK (rack != nullptr && rack->instruments.size() == 1);
    auto& slicer = *rack->instruments[0];

    CHECK (issue353::near (issue353::speedAfterSlide (slicer, 62, 65), 3.0));         // D5 (slice 3) -> F5: +3, not +5
    CHECK (issue353::near (issue353::speedAfterSlide (slicer, 63, 60), -3.0));        // D#5 -> C5: -3, not 0
    CHECK (issue353::near (issue353::speedAfterSlide (slicer, 61, 73), 12.0));        // C#5 -> C#6: an octave, not +13
    CHECK (issue353::near (issue353::speedAfterSlide (slicer, 60, 67), 7.0));         // C5: the same either way
    CHECK (issue353::near (issue353::speedAfterSlide (slicer, 62, 64, 50.0f), 2.5)); // the slide note's fine pitch

    // a slice on its own key (FL's SliceKeyMenu): slice 3 on C6 slides from C6
    state.slices[2].key = 72;
    auto keyed = RackState::build (issue160::song (state, 0.78f), rack.get(), 44100.0, f);
    CHECK (issue353::near (issue353::speedAfterSlide (*keyed->instruments[0], 72, 74), 2.0));
}

TEST (issue353_sampler_slide_still_counts_from_c5)
{
    // an unsliced Sampler note: the slide goes to the slide note's key (from the sample's own pitch at C5), unchanged
    auto inst = lynx::makeInstrument (lynx::InstrumentKind::sampler, issue353::ramp());
    inst->prepare (44100.0);
    CHECK (issue353::near (issue353::speedAfterSlide (*inst, 64, 67), 3.0)); // E5 -> G5: from +4 to +7 st
    CHECK (issue353::near (issue353::speedAfterSlide (*inst, 60, 72), 12.0));
}
