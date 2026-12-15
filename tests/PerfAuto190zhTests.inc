// Round 190zh (0.1.35 item 4, automation@256): inside RackRenderer::process the effects' live meters
// (ProcessTimes::effectMeters) are stored once, when the block ends, as each effect's controlOutput() stands after its
// last piece. A reader after the block sees what the per-piece stores left before; a slot switched off clears them.

TEST (s190zh_effect_meters_once_per_block)
{
    using namespace lynx;
    Song song;
    song.bpm = 124.0;
    song.mixer = Song::defaultMixer (2);
    song.mixer[1].effects.push_back (makeEffectSlot (EffectKind::compressor));
    song.mixer[1].effects.push_back (makeEffectSlot (EffectKind::facetEq));
    song.mixer[2].effects.push_back (makeEffectSlot (EffectKind::compressor));
    ChannelDef ch;
    ch.instrument = InstrumentKind::synth;
    ch.synth = perfprojects::presetAt (3);
    ch.mixerTrack = 1;
    song.channels.push_back (ch);
    auto& p = song.patterns.emplace_back();
    for (int e = 0; e < 32; ++e) // (notes every eighth: a 2,048-sample block is cut at each)
        p.notes.push_back (perfprojects::makeNote (0, e * 0.5, 0.4, 48 + (e * 5) % 24, 0.9f));
    Clip clip;
    clip.pattern = 0;
    clip.track = 0;
    clip.length = p.effectiveLength (song.meter());
    song.playlist.push_back (clip);
    song.mode = PlayMode::song;
    auto state = RackState::build (song, nullptr, 44100.0, [] (const std::string&) { return std::shared_ptr<SampleData>(); });
    RackRenderer renderer;
    renderer.prepare (44100.0, 2048);
    std::vector<float> l (2048), r (2048);
    const auto tps = ticksPerSample (song.bpm, 44100.0);
    auto& meters = renderer.processTimes().effectMeters;
    int checked = 0, moving = 0;
    for (int pos = 0, b = 0; pos + 2048 <= 44100 * 3; pos += 2048, ++b)
    {
        renderer.process (state.get(), true, pos * tps, 2048, l.data(), r.data());
        for (int s = 0; s < 2; ++s)
        {
            const auto key = (std::size_t) (1 * maxEffectSlots + s) * ProcessTimes::meterOutputs;
            for (int o = 0; o < ProcessTimes::meterOutputs; ++o)
            {
                const auto want = state->effects[1][(std::size_t) s]->controlOutput (o);
                const auto got = meters[key + (std::size_t) o].load();
                CHECK (got == want || (std::isnan (got) && std::isnan (want)));
                ++checked;
            }
        }
        moving += meters[(std::size_t) (1 * maxEffectSlots) * ProcessTimes::meterOutputs].load() > 0.0f ? 1 : 0;
    }
    CHECK (checked > 0);
    CHECK (moving > 0); // (the compressor's gain reduction moves)

    // a slot whose Mix is 0 is skipped: its meters are zeros after the block, as before
    auto quiet = song;
    quiet.mixer[1].effects[0].mix = 0.0f;
    auto state2 = RackState::build (quiet, nullptr, 44100.0, [] (const std::string&) { return std::shared_ptr<SampleData>(); });
    for (int pos = 0; pos + 2048 <= 44100; pos += 2048)
        renderer.process (state2.get(), true, pos * tps, 2048, l.data(), r.data());
    for (int o = 0; o < ProcessTimes::meterOutputs; ++o)
        CHECK (meters[(std::size_t) (1 * maxEffectSlots) * ProcessTimes::meterOutputs + (std::size_t) o].load() == 0.0f);
}
