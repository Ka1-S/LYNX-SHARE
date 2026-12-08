// Round 190wv (0.1.35 perf fix batch 6, audit W4): the Ctrl+wheel zoom glide (core/EditorGestures.h ZoomGlide) and LYNX's
// Pitch shift reporting its delay to PDC from slot engine revision 6 on.

TEST (perf190wv_zoom_glide_lands_on_the_jump)
{
    using lynx::gesture::ZoomGlide;
    // one notch: the glide's frames end exactly on the jump's zoom, with the anchor's tick in place all the way
    double ppt = 0.05, scroll = 960.0;
    const auto anchor = 300.0, anchorTick = scroll + anchor / ppt;
    const auto jump = ppt * lynx::gesture::wheelZoomFactor (1.0, false);
    ZoomGlide g;
    g.aim (ppt, lynx::gesture::wheelZoomFactor (1.0, false), 0.001, 10.0, anchor);
    int frames = 0;
    double last = ppt;
    while (g.step (ppt, scroll) && frames < 200)
    {
        ++frames;
        CHECK (ppt > last - 1.0e-15); // (zooming in: never back)
        last = ppt;
        CHECK (std::abs (scroll + anchor / ppt - anchorTick) < 1.0e-6);
    }
    CHECK (! g.active);
    CHECK (ppt == jump);
    CHECK (frames > 3 && frames < 30); // (spread over a few frames, not a jump and not a crawl)
    // two notches in a row: the second adds to where the first was going
    ZoomGlide h;
    double p2 = 0.05, s2 = 0.0;
    h.aim (p2, 1.2, 0.001, 10.0, 0.0);
    h.step (p2, s2);
    h.aim (p2, 1.2, 0.001, 10.0, 0.0);
    while (h.step (p2, s2)) {}
    CHECK (std::abs (p2 - 0.05 * 1.2 * 1.2) < 1.0e-12);
    // the limits hold, and a zoom made by something else meanwhile stops the glide where it is
    ZoomGlide k;
    double p3 = 9.0, s3 = 0.0;
    k.aim (p3, 1.2 * 1.2, 0.001, 10.0, 0.0);
    CHECK (k.target == 10.0);
    k.step (p3, s3);
    p3 = 2.0; // (Zoom to fit, a keyboard zoom...)
    CHECK (! k.step (p3, s3));
    CHECK (p3 == 2.0 && ! k.active);
}

TEST (perf190wv_pitch_shift_reports_its_delay_from_revision_6)
{
    for (const int rev : { 3, 5, 6 })
    {
        auto slot = lynx::makeEffectSlot (lynx::EffectKind::pitchShift);
        slot.engineRev = rev;
        auto fx = lynx::makeEffect (slot);
        CHECK (fx != nullptr);
        fx->prepare (48000.0);
        const auto before = fx->latencySamples();
        std::vector<float> l (512, 0.0f), r (512, 0.0f);
        fx->process (l.data(), r.data(), 512, slot.params, 120.0);
        const auto after = fx->latencySamples();
        if (rev < 6)
            CHECK (before == 0 && after == 0); // (a project saved before: unreported, as it played)
        else
        {
            CHECK (before == after); // (known before the first block: the mixer's delay compensation plans with it)
            CHECK (after == 1441);   // (1 + the default 60 ms window / 2 at 48 kHz, fxprobe's measured delay)
        }
    }
}
