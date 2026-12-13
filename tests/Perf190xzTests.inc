// Round 190xz (audit row 294): the Channel rack's activity lights step on the rack's frames (display rate), not a 30 Hz
// timer: the decay is per second of display time, the same fade at any frame rate, and the frames stop once the lights
// rest (a held note's steady shade included).
TEST (perf190xz_activity_light_fades_per_second_and_rests)
{
    using namespace lynx::activity;
    // one 1/30 s step is the old per-tick law bit for bit
    Light a, b;
    step (a, 0, false, true);
    step (b, 0, false, true);
    CHECK (step (a, 1, true, true) == peak && step (b, 1, true, true) == peak);
    CHECK (step (a, 1, true, true, tickMs) == held + (peak - held) * holdDecay);
    // the same time in four 1/120 s frames lands on the same level (within float rounding)
    for (int f = 0; f < 4; ++f)
        step (b, 1, true, true, tickMs / 4.0);
    CHECK (std::abs (a.level - b.level) < 1.0e-4f);
    // a held note settles on its steady shade: resting, the frames may stop
    CHECK (! resting (a, true, true));
    for (int f = 0; f < 60; ++f)
        step (a, 1, true, true, tickMs);
    CHECK (resting (a, true, true) && ! wantsStep (a, 1, true, true));
    // a release, a new note: steps wanted; dark after the release: resting
    CHECK (wantsStep (a, 1, false, true));
    CHECK (wantsStep (a, 2, true, true));
    for (int f = 0; f < 30; ++f)
        step (a, 1, false, true, tickMs);
    CHECK (a.level == 0.0f && resting (a, false, true) && ! wantsStep (a, 1, false, true));
    // the release fades as fast at 144 Hz as at 30 Hz (dark within 0.3 s either way, not 5x sooner)
    Light c;
    step (c, 0, false, true);
    step (c, 1, false, true);
    int frames = 0;
    while (step (c, 1, false, true, 1000.0 / 144.0) > 0.0f && frames < 400)
        ++frames;
    CHECK (frames * (1000.0 / 144.0) > 100.0 && frames * (1000.0 / 144.0) < 300.0);
    // Animations off: on while sounding, steady
    Light d;
    step (d, 0, false, false);
    CHECK (wantsStep (d, 0, true, false));
    step (d, 0, true, false);
    CHECK (resting (d, true, false) && ! wantsStep (d, 0, true, false) && wantsStep (d, 0, false, false));
}
