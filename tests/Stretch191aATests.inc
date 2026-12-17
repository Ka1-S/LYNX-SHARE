// Round 191a-A (0.1.35 engine part 11, the coordinator's STRICT gate on round 190zu-B's General percussive law): the law is
// switched off (generalPercussiveLaw, core/TimeStretch.h). A revision-23 channel's General stretch renders as revision 22's,
// bit for bit, at every ratio and along warp maps; its cache key is revision 22's.

TEST (stretch191aa_general_law_off)
{
    using namespace lynx;
    CHECK (! generalPercussiveLaw);
    SamplerSettings s;
    const auto now = stretchOptionsOf (s, StretchOptions::stretchRev), before = stretchOptionsOf (s, 22);
    CHECK (now.engineRev == StretchOptions::stretchRev); // (the revision still reaches the stretch: the switch is in the law)
    CHECK (stretchOptionsKey (now, StretchMethod::general) == stretchOptionsKey (before, StretchMethod::general));
    for (const double rate : { 44100.0, 48000.0 })
    {
        const auto hits = stretch190zub::signal190zub (0, rate, 3.0, 13u);  // (a drum loop: every attack a hit, stereo)
        const auto tone = stretch190zub::signal190zub (1, rate, 3.0, 13u);  // (no attacks)
        const auto mixed = stretch190zub::signal190zub (2, rate, 3.0, 13u); // (mostly tonal attacks)
        for (const auto* source : { &hits, &tone, &mixed })
            for (const auto ratio : { 0.5, 0.75, 0.8, 0.95, 1.05, 1.25, 1.5, 2.0 })
            {
                const auto a = timeStretch (*source, ratio, StretchMethod::general, 0.0, before);
                const auto b = timeStretch (*source, ratio, StretchMethod::general, 0.0, now);
                CHECK (a != nullptr && b != nullptr);
                if (a != nullptr && b != nullptr)
                    CHECK (a->left == b->left && a->right == b->right);
            }
        // warp maps: expanding, compressing and both — as revision 22's
        StretchMap expands { { 0.0, 0.0 }, { rate, rate * 1.05 }, { rate * 3.0, rate * 4.05 } };
        StretchMap both { { 0.0, 0.0 }, { rate, rate * 0.6 }, { rate * 3.0, rate * 4.0 } };
        StretchMap compresses { { 0.0, 0.0 }, { rate, rate * 0.95 }, { rate * 3.0, rate * 2.0 } };
        for (const auto* map : { &expands, &both, &compresses })
        {
            const auto m1 = timeStretchMapped (hits, *map, StretchMethod::general, 0.0, before);
            const auto m2 = timeStretchMapped (hits, *map, StretchMethod::general, 0.0, now);
            CHECK (m1 != nullptr && m2 != nullptr);
            if (m1 != nullptr && m2 != nullptr)
                CHECK (m1->left == m2->left && m1->right == m2->right);
        }
    }
}
