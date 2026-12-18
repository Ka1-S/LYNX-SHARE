// --- Round 191a-B (A-LYNXSoundfont, ChannelDef::engineRev 24): FL's SoundFont Player follows its "EMU volume envelope"
// option in the velocity law: on, 40·log10(v / 127) dB from velocity 127 (the SF2 default curve); off, 15 dB a decade
// (round 190qo). Velocity 128 plays exactly as 127. Measured on FL 2026's /R renders of FL's own Default.sf2
// (/mnt/e/lynx-work/engine035k_191a/b/flr). Below revision 24 the 15-dB law alone, as before.

namespace fx191ab
{
// the steady level (rms after 0.1 s) of one note of the test font at a velocity (0..1, FL's velocity / 128)
inline double sfLevel (lynx::ChannelDef c, float velocity, int key = 60)
{
    using namespace lynx;
    Song s;
    s.mixer = Song::defaultMixer (2);
    s.bpm = 120.0;
    c.mixerTrack = 1;
    s.channels.push_back (c);
    s.patterns.emplace_back();
    Note n;
    n.key = key;
    n.length = ppq * 4;
    n.velocity = velocity;
    s.patterns[0].notes = { n };
    s.patterns[0].lengthTicks = (std::int64_t) (ppq * 8);
    s.mode = PlayMode::pattern;
    auto state = RackState::build (s, nullptr, 48000.0, [] (const std::string&) -> std::shared_ptr<const SampleData> { return {}; });
    RackRenderer r;
    r.prepare (48000.0, 512);
    std::vector<float> out;
    const auto tps = 120.0 / 60.0 * ppq / 48000.0;
    for (int done = 0; done < 48000; done += 512)
    {
        std::vector<float> l (512), rr (512);
        r.process (state.get(), true, done * tps, 512, l.data(), rr.data(), nullptr);
        out.insert (out.end(), l.begin(), l.end());
    }
    double sum = 0.0;
    for (std::size_t i = 4800; i < out.size(); ++i)
        sum += (double) out[i] * (double) out[i];
    return std::sqrt (sum / (double) (out.size() - 4800));
}
} // namespace fx191ab

TEST (sf191aB_emu_envelope_velocity_law_at_revision_24)
{
    using namespace lynx;
    const auto folder = std::filesystem::temp_directory_path() / ("lynx-191ab-sf-" + processTempTag());
    std::filesystem::create_directories (folder);
    const auto path = (folder / "font.sf2").string();
    {
        const auto bytes = sf::makeTestFont ({ { "Tone", 0, 0 } }, 1);
        std::ofstream out (path, std::ios::binary);
        out.write ((const char*) bytes.data(), (std::streamsize) bytes.size());
    }
    const auto keep = sf::FontLibrary::instance().getNow (path);
    const auto dB = [] (double a, double b) { return 20.0 * std::log10 (a / b); };
    auto emu = sf::makeChannel (path, 0, 0);
    CHECK (emu.engineRev == ChannelDef {}.engineRev && emu.engineRev >= 24);
    emu.modelParams[(std::size_t) sf::pEmuEnvelope] = 1.0f;
    emu.modelParams[(std::size_t) sf::pResampling] = 0.0f; // (Crunchy: the same interpolation at both revisions)
    auto emuOld = emu;
    emuOld.engineRev = 23;
    const auto v100 = 100.0f / 128.0f, v127 = 127.0f / 128.0f, v64 = 64.0f / 128.0f;
    const auto e127 = fx191ab::sfLevel (emu, v127), e100 = fx191ab::sfLevel (emu, v100), e64 = fx191ab::sfLevel (emu, v64);
    std::printf ("  EMU on, rev 24: 100 / 64 against 127: %.3f / %.3f dB (FL -4.153 / -11.905)\n", dB (e100, e127), dB (e64, e127));
    CHECK (std::abs (dB (e100, e127) - 40.0 * std::log10 (100.0 / 127.0)) < 0.02);
    CHECK (std::abs (dB (e64, e127) - 40.0 * std::log10 (64.0 / 127.0)) < 0.02);
    CHECK (fx191ab::sfLevel (emu, 1.0f) == e127); // (velocity 128 plays as 127)
    // the option off: the 15-dB law, the same as before below 127
    auto plain = sf::makeChannel (path, 0, 0);
    plain.modelParams[(std::size_t) sf::pResampling] = 0.0f;
    auto plainOld = plain;
    plainOld.engineRev = 23;
    const auto p127 = fx191ab::sfLevel (plain, v127), p100 = fx191ab::sfLevel (plain, v100);
    CHECK (std::abs (dB (p100, p127) - 15.05 * std::log10 (100.0 / 127.0)) < 0.01);
    CHECK (std::abs (dB (p100, fx191ab::sfLevel (plainOld, v100))) < 0.01 && p127 == fx191ab::sfLevel (plainOld, v127));
    CHECK (fx191ab::sfLevel (plain, 1.0f) == p127);
    // both laws meet at 127
    CHECK (std::abs (dB (e127, p127)) < 1.0e-6);
    // revision 23: the 15-dB law with the option on too (old projects keep their sound)
    const auto o127 = fx191ab::sfLevel (emuOld, v127), o100 = fx191ab::sfLevel (emuOld, v100);
    CHECK (std::abs (dB (o100, o127) - 15.0 * std::log10 (100.0 / 127.0)) < 0.02);
    CHECK (o127 == e127);
    std::error_code ec;
    std::filesystem::remove_all (folder, ec);
}

// the font's attenuation with the EMU option off: 2^(−cB / 160) at revision 24 (FL: −7.526 dB at 200 cB), EMU's 0.04 dB
// per cB with it on and below revision 24 (−8.000 dB)
TEST (sf191aB_attenuation_law_follows_the_emu_option_at_revision_24)
{
    using namespace lynx;
    const auto folder = std::filesystem::temp_directory_path() / ("lynx-191ab-sfa-" + processTempTag());
    std::filesystem::create_directories (folder);
    const auto plainPath = (folder / "plain.sf2").string(), attPath = (folder / "att.sf2").string();
    {
        const auto bytes = sf::makeTestFont ({ { "Tone", 0, 0 } }, 1);
        auto att = bytes;
        // the zones' velocity range (op 44, the whole range with one layer) becomes initialAttenuation (op 48) 200 cB
        int changed = 0;
        for (std::size_t i = 0; i + 8 <= att.size(); ++i)
            if (std::memcmp (att.data() + i, "igen", 4) == 0)
            {
                std::uint32_t size = 0;
                std::memcpy (&size, att.data() + i + 4, 4);
                for (std::size_t k = i + 8; k + 4 <= i + 8 + size && k + 4 <= att.size(); k += 4)
                    if (att[k] == 44 && att[k + 1] == 0)
                    {
                        att[k] = 48;
                        att[k + 2] = 200;
                        att[k + 3] = 0;
                        ++changed;
                    }
                break;
            }
        CHECK (changed == 2);
        std::ofstream (plainPath, std::ios::binary).write ((const char*) bytes.data(), (std::streamsize) bytes.size());
        std::ofstream (attPath, std::ios::binary).write ((const char*) att.data(), (std::streamsize) att.size());
    }
    const auto keepA = sf::FontLibrary::instance().getNow (plainPath), keepB = sf::FontLibrary::instance().getNow (attPath);
    const auto dB = [] (double a, double b) { return 20.0 * std::log10 (a / b); };
    const auto v = 100.0f / 128.0f;
    auto plain = sf::makeChannel (plainPath, 0, 0), att = sf::makeChannel (attPath, 0, 0);
    plain.modelParams[(std::size_t) sf::pResampling] = att.modelParams[(std::size_t) sf::pResampling] = 0.0f;
    const auto off = dB (fx191ab::sfLevel (att, v), fx191ab::sfLevel (plain, v));
    plain.modelParams[(std::size_t) sf::pEmuEnvelope] = att.modelParams[(std::size_t) sf::pEmuEnvelope] = 1.0f;
    const auto on = dB (fx191ab::sfLevel (att, v), fx191ab::sfLevel (plain, v));
    plain.modelParams[(std::size_t) sf::pEmuEnvelope] = att.modelParams[(std::size_t) sf::pEmuEnvelope] = 0.0f;
    plain.engineRev = att.engineRev = 23;
    const auto old = dB (fx191ab::sfLevel (att, v), fx191ab::sfLevel (plain, v));
    std::printf ("  200 cB: EMU off %.3f, on %.3f, rev 23 %.3f dB (FL -7.526 / -8.000)\n", off, on, old);
    CHECK (std::abs (off + 7.526) < 0.01 && std::abs (on + 8.0) < 0.01 && std::abs (old + 8.0) < 0.01);
    std::error_code ec;
    std::filesystem::remove_all (folder, ec);
}

// --- Round 191a-B (A-FLFLStudioMobile, A-GMSynthFLM; ChannelDef::engineRev 24): FL's "FL Studio Mobile" app plugin
// never reads FL's channel volume / pan (the "FL Studio Mobile Rack" plugin does): the imported app channel plays at
// 0 dB, centred; a Rack generator keeps FL's channel volume and pan.
TEST (flm191aB_flp_mobile_app_ignores_fl_channel_volume_and_pan)
{
    using namespace lynx;
    namespace t = flm190zv;
    const auto saw = flm182c::rack (flm::kindNormal, { flm190jv::saw (2) });
    auto app = t::appProject (t::appState ({ saw }));
    auto rack = flm190fn::flpWithRack (flm190fn::rackState (saw), 3);
    for (auto* p : { &app, &rack })
    {
        p->channels[0].volume = 10000; // (FL's default 78 %)
        p->channels[0].pan = 9000;
    }
    FlpImportReport ra, rr;
    const auto a = importFlp (app, flm190jv::options (ra));
    const auto r = importFlp (rack, flm190jv::options (rr));
    CHECK (a.channels.size() == 1 && r.channels.size() == 1);
    if (a.channels.empty() || r.channels.empty())
        return;
    CHECK (a.channels[0].instrument != InstrumentKind::synth && a.channels[0].engineRev >= 24);
    CHECK (a.channels[0].volume == 1.0f && a.channels[0].pan == 0.0f);
    std::printf ("  app volume %.4f pan %.3f; Rack volume %.4f pan %.3f\n", a.channels[0].volume, a.channels[0].pan, r.channels[0].volume, r.channels[0].pan);
    CHECK (r.channels[0].volume < 0.95f); // (FL's channel volume kept on a Rack generator)
    CHECK (a.channels[0].modelParams == r.channels[0].modelParams);
}

// --- Round 191a-B (A-LYNXSoundfont, ChannelDef::engineRev 24): "Standard" resampling is FL's 8-tap Kaiser sinc whose
// cut-off falls a semitone per level of ratio, taps not normalised: a sample played 23 semitones up (ratio 3.78, level 23)
// loses 4.30 dB (FL's renders: 4.37); a ratio of exactly 1 copies the samples (the same bits as before); Crunchy (linear)
// does not change; below revision 24 the Hermite as before.
TEST (sf191aB_fl_standard_resampling_at_revision_24)
{
    using namespace lynx;
    const auto folder = std::filesystem::temp_directory_path() / ("lynx-191ab-sfr-" + processTempTag());
    std::filesystem::create_directories (folder);
    const auto p48 = (folder / "f48.sf2").string(), p44 = (folder / "f44.sf2").string();
    for (const auto& [path, rate] : { std::pair { p48, 48000 }, std::pair { p44, 44100 } })
    {
        const auto bytes = sf::makeTestFont ({ { "Tone", 0, 0 } }, 1, rate); // (zone 60…127: a 523 Hz sine, root 72)
        std::ofstream (path, std::ios::binary).write ((const char*) bytes.data(), (std::streamsize) bytes.size());
    }
    const auto keepA = sf::FontLibrary::instance().getNow (p48), keepB = sf::FontLibrary::instance().getNow (p44);
    const auto dB = [] (double a, double b) { return 20.0 * std::log10 (a / b); };
    const auto v = 127.0f / 128.0f; // (velocity 127: the same velocity gain at both revisions)
    auto c = sf::makeChannel (p48, 0, 0);
    CHECK ((int) c.modelParams[(std::size_t) sf::pResampling] == 1); // (Standard by default, as FL)
    auto old = c;
    old.engineRev = 23;
    CHECK (fx191ab::sfLevel (c, v, 72) == fx191ab::sfLevel (old, v, 72)); // (48 kHz at its root: ratio 1, copied)
    // 44.1 kHz font at 48 kHz: key 95 = ratio 3.469, level 21 (the kernel at 523 Hz: −3.56 dB); key 87 = 2.185, level 13
    auto c44 = sf::makeChannel (p44, 0, 0);
    auto old44 = c44;
    old44.engineRev = 23;
    const auto up = dB (fx191ab::sfLevel (c44, v, 95), fx191ab::sfLevel (old44, v, 95));
    const auto mid = dB (fx191ab::sfLevel (c44, v, 87), fx191ab::sfLevel (old44, v, 87));
    std::printf ("  Standard, ratio 3.47 / 2.19: rev 24 against rev 23 %.3f / %.3f dB (FL's kernel -3.56 / -1.13)\n", up, mid);
    CHECK (std::abs (up + 3.56) < 0.1);
    CHECK (std::abs (mid + 1.13) < 0.1);
    // Crunchy: unchanged
    c44.modelParams[(std::size_t) sf::pResampling] = 0.0f;
    old44.modelParams[(std::size_t) sf::pResampling] = 0.0f;
    CHECK (fx191ab::sfLevel (c44, v, 95) == fx191ab::sfLevel (old44, v, 95));
    std::error_code ec;
    std::filesystem::remove_all (folder, ec);
}
