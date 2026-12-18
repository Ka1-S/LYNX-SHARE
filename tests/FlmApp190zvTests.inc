// --- Round 190zv (A-GMSynthFLM, A-FLFLStudioMobile): the "FL Studio Mobile" generator of an .flp (the whole FLM app inside
// FL). FL saves its state as "SSLF" + a whole FLM project (round 190zv's FL captures: FL 2026 saved three projects with one
// SuperSaw / GMSynth / 3x Osc channel); FL's notes play the project's one instrument channel. Its rack is imported as an
// "FL Studio Mobile Rack" generator's. Every state is written by the tests (flm182c's helpers).

namespace flm190zv
{
using Bytes = flm182c::Bytes;
namespace flm = lynx::flm;

// the app's state: "SSLF" + "10LF" HEAD, the master rack and `racks`, then the master channel and one channel per rack
inline Bytes appState (std::initializer_list<Bytes> racks)
{
    Bytes body;
    flm182c::tag (body, "10LF");
    body = flm182c::cat ({ body, flm182c::head ("Untitled", 120.0), flm182c::rack (flm::kindMaster, {}) });
    for (const auto& r : racks)
        body = flm182c::cat ({ body, r });
    body = flm182c::cat ({ body, flm182c::channel (flm::kindMaster, "MASTER", 0, {}) });
    for (std::size_t k = 0; k < racks.size(); ++k)
        body = flm182c::cat ({ body, flm182c::channel (flm::kindNormal, "SuperSaw " + std::to_string (k + 1), (double) (k + 1), {}) });
    return flm182c::chunk ("SSLF", body);
}

inline ::flp::Project appProject (const Bytes& state)
{
    auto p = flm190fn::flpWithRack (state, 3);
    p.channels[0].pluginName = "FL Studio Mobile";
    return p;
}
} // namespace flm190zv

TEST (flm190zv_flp_mobile_app_plays_its_instrument_channel)
{
    using namespace lynx;
    namespace t = flm190zv;
    const auto saw = flm182c::rack (flm::kindNormal, { flm190jv::saw (2) });
    FlpImportReport report, rackReport;
    const auto s = importFlp (t::appProject (t::appState ({ saw })), flm190jv::options (report));
    const auto r = importFlp (flm190fn::flpWithRack (flm190fn::rackState (saw), 3), flm190jv::options (rackReport));
    CHECK (s.channels.size() == 1 && r.channels.size() == 1);
    if (s.channels.empty() || r.channels.empty())
        return;
    // the app's one instrument channel plays exactly as the same rack in an "FL Studio Mobile Rack" generator
    CHECK (s.channels[0].instrument != InstrumentKind::synth);
    CHECK (s.channels[0].instrument == r.channels[0].instrument);
    CHECK (s.channels[0].modelParams == r.channels[0].modelParams);
    CHECK (s.channels[0].pluginState == r.channels[0].pluginState);
    CHECK (s.channels[0].flOrigin.plugin == "FL Studio Mobile");
    CHECK (report.converted.count ("FL Studio Mobile") == 1);
    CHECK (report.unsupported.empty());
}

TEST (flm190zv_flp_mobile_app_with_several_or_no_instruments_keeps_the_stand_in)
{
    using namespace lynx;
    namespace t = flm190zv;
    const auto saw = flm182c::rack (flm::kindNormal, { flm190jv::saw (2) });
    FlpImportReport two;
    const auto s = importFlp (t::appProject (t::appState ({ saw, saw })), flm190jv::options (two));
    CHECK (s.channels.size() == 1 && s.channels[0].instrument == InstrumentKind::synth);
    CHECK (two.unsupported.count ("FL Studio Mobile (several instrument channels: not reproduced yet); played with a LYNX SHARE synth preset") == 1);
    FlpImportReport none;
    const auto e = importFlp (t::appProject (t::appState ({ flm182c::rack (flm::kindNormal, { flm190jv::filter (3) }) })), flm190jv::options (none));
    CHECK (e.channels.size() == 1 && e.channels[0].instrument == InstrumentKind::synth);
    CHECK (none.unsupported.count ("FL Studio Mobile (no instrument channel); played with a LYNX SHARE synth preset") == 1);
    // a damaged state
    FlpImportReport bad;
    auto broken = t::appState ({ saw });
    broken.resize (40);
    const auto b = importFlp (t::appProject (broken), flm190jv::options (bad));
    CHECK (b.channels.size() == 1 && b.channels[0].instrument == InstrumentKind::synth);
    CHECK (bad.unsupported.count ("FL Studio Mobile (state not readable); played with a LYNX SHARE synth preset") == 1);
}

// --- Round 190zv (A-LYNXSoundfont, ChannelDef::engineRev 24): the SoundFont takes the filter's resonance off the level as
// FL's SoundFont Player does (FL 2026's renders of Default.sf2 copies at Q 0…960 cB: 0.5 dB per dB of Q above 2.24 dB).
// The filter and its resonance are the same at both revisions: the level ratio is exactly the compensation.
TEST (sf190zv_resonance_level_compensation_at_revision_24)
{
    using namespace lynx;
    const auto folder = std::filesystem::temp_directory_path() / ("lynx-190zv-sf-" + processTempTag());
    std::filesystem::create_directories (folder);
    const auto path = (folder / "font.sf2").string();
    {
        const auto bytes = sf::makeTestFont ({ { "Tone", 0, 0 } }, 1);
        std::ofstream out (path, std::ios::binary);
        out.write ((const char*) bytes.data(), (std::streamsize) bytes.size());
    }
    const auto keep = sf::FontLibrary::instance().getNow (path);
    const auto render = [] (ChannelDef c) {
        Song s;
        s.mixer = Song::defaultMixer (2);
        s.bpm = 120.0;
        c.mixerTrack = 1;
        s.channels.push_back (c);
        s.patterns.emplace_back();
        Note n;
        n.key = 60;
        n.length = ppq * 4;
        n.velocity = 100.0f / 128.0f;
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
    };
    auto c = sf::makeChannel (path, 0, 0);
    CHECK (c.engineRev == ChannelDef {}.engineRev && c.engineRev >= 24);
    c.modelParams[(std::size_t) sf::pResonance] = 0.5f; // (LYNX's resonance knob: 12 dB of Q)
    c.modelParams[(std::size_t) sf::pResampling] = 0.0f; // (round 191a-B: Crunchy, so revision 24's Standard kernel stays out)
    auto old = c;
    old.engineRev = 23;
    const auto now = render (c), before = render (old);
    std::printf ("  soundfont resonance level: rev 24 %.5f, rev 23 %.5f (%.2f dB)\n", now, before, 20.0 * std::log10 (now / before));
    CHECK (before > 0.0 && std::abs (20.0 * std::log10 (now / before) + 0.5 * (12.0 - 2.24)) < 0.05);
    // no resonance: the same level at both revisions (round 191a-B: within 0.01 dB — revision 24's velocity law
    // without the EMU option is 15.05 dB a decade from velocity 127, −0.003 dB at velocity 100)
    c.modelParams[(std::size_t) sf::pResonance] = 0.0f;
    old.modelParams[(std::size_t) sf::pResonance] = 0.0f;
    CHECK (std::abs (20.0 * std::log10 (render (c) / render (old))) < 0.01);
    std::error_code ec;
    std::filesystem::remove_all (folder, ec);
}
