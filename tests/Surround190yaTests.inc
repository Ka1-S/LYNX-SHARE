// --- Issue #289 (round 190ya): the N-channel Master, the fold-down, the WAV channel mask, the Surround Panner (VBAP) ---
// (core/Surround.h, core/SurroundPanner.h, RackRenderer's bed routes)
#include "core/Surround.h"
#include "core/SurroundPanner.h"

TEST (surround190ya_layouts_labels_masks)
{
    namespace s = lynx::surround;
    CHECK (s::layoutOf (2) == 2 && s::layoutOf (6) == 6 && s::layoutOf (8) == 8 && s::layoutOf (12) == 12);
    CHECK (s::layoutOf (0) == 2 && s::layoutOf (4) == 2 && s::layoutOf (7) == 2 && s::layoutOf (64) == 2);
    CHECK (std::string (s::layoutName (6)) == "5.1" && std::string (s::layoutName (8)) == "7.1" && std::string (s::layoutName (12)) == "7.1.4"
           && std::string (s::layoutName (2)) == "Stereo");
    const char* five[] { "L", "R", "C", "LFE", "Ls", "Rs" };
    for (int k = 0; k < 6; ++k)
        CHECK (std::string (s::channelLabel (6, k)) == five[k]);
    CHECK (std::string (s::channelLabel (8, 6)) == "Lrs" && std::string (s::channelLabel (12, 11)) == "Rtr" && std::string (s::channelLabel (6, 6)).empty());
    CHECK (s::isLfe (6, 3) && s::isLfe (12, 3) && ! s::isLfe (2, 3) && ! s::isLfe (6, 2));

    // WAVE_FORMAT_EXTENSIBLE masks (ksmedia.h): 5.1 surround, 7.1 surround, 7.1 + 4 tops
    CHECK (s::channelMask (6) == 0x60Fu);
    CHECK (s::channelMask (8) == 0x63Fu);
    CHECK (s::channelMask (12) == 0x2D63Fu);
    CHECK (s::channelMask (2) == 0x3u);
    for (const auto n : s::layouts) // one bit per channel
        CHECK (std::popcount (s::channelMask (n)) == n);
    // the file's order is the mask's bit order: 7.1's rears (BL BR) before its sides (SL SR)
    for (int f = 0; f < 6; ++f)
        CHECK (s::fileChannelSource (6, f) == f);
    const int seven[] { 0, 1, 2, 3, 6, 7, 4, 5 };
    for (int f = 0; f < 8; ++f)
        CHECK (s::fileChannelSource (8, f) == seven[f]);
    const int twelve[] { 0, 1, 2, 3, 6, 7, 4, 5, 8, 9, 10, 11 };
    for (int f = 0; f < 12; ++f)
        CHECK (s::fileChannelSource (12, f) == twelve[f]);
}

TEST (surround190ya_fold_down_itu_bs775)
{
    namespace s = lynx::surround;
    // ITU-R BS.775-3 table 2 (3/2 -> 2/0): Lo = L + 0.7071 C + 0.7071 Ls, Ro = R + 0.7071 C + 0.7071 Rs, the LFE left out
    CHECK (s::foldGain (6, 0).left == 1.0f && s::foldGain (6, 0).right == 0.0f);
    CHECK (s::foldGain (6, 1).left == 0.0f && s::foldGain (6, 1).right == 1.0f);
    CHECK (std::abs (s::foldGain (6, 2).left - 0.70710678f) < 1e-7f && s::foldGain (6, 2).left == s::foldGain (6, 2).right);
    CHECK (s::foldGain (6, 3).left == 0.0f && s::foldGain (6, 3).right == 0.0f);
    CHECK (std::abs (s::foldGain (6, 4).left - 0.70710678f) < 1e-7f && s::foldGain (6, 4).right == 0.0f);
    CHECK (s::foldGain (6, 5).left == 0.0f && std::abs (s::foldGain (6, 5).right - 0.70710678f) < 1e-7f);
    // 7.1 / 7.1.4: rears and heights on their own side at -3 dB
    CHECK (std::abs (s::foldGain (8, 6).left - 0.70710678f) < 1e-7f && s::foldGain (8, 7).left == 0.0f);
    CHECK (std::abs (s::foldGain (12, 10).left - 0.70710678f) < 1e-7f && std::abs (s::foldGain (12, 11).right - 0.70710678f) < 1e-7f);

    // in place, on a block
    std::vector<float> l (4, 0.1f), r (4, 0.2f), c (4, 1.0f), lfe (4, 0.9f), ls (4, 0.5f), rs (4, -0.5f);
    const float* extra[] { c.data(), lfe.data(), ls.data(), rs.data() };
    s::foldInto (6, extra, l.data(), r.data(), 4);
    CHECK (std::abs (l[2] - (0.1f + 0.70710678f * 1.0f + 0.70710678f * 0.5f)) < 1e-6f);
    CHECK (std::abs (r[2] - (0.2f + 0.70710678f * 1.0f - 0.70710678f * 0.5f)) < 1e-6f);
}

TEST (surround190ya_vbap_gains)
{
    namespace s = lynx::surround;
    std::array<float, s::maxChannels> g {};
    // on a speaker: that speaker alone
    s::vbapGains (6, 0.0f, 0.0f, g);
    CHECK (std::abs (g[2] - 1.0f) < 1e-5f && g[0] < 1e-5f && g[1] < 1e-5f && g[3] == 0.0f);
    s::vbapGains (6, -30.0f, 0.0f, g);
    CHECK (std::abs (g[0] - 1.0f) < 1e-5f && g[2] < 1e-5f);
    s::vbapGains (6, 110.0f, 0.0f, g);
    CHECK (std::abs (g[5] - 1.0f) < 1e-5f);
    s::vbapGains (8, -135.0f, 0.0f, g);
    CHECK (std::abs (g[6] - 1.0f) < 1e-5f);
    s::vbapGains (8, 90.0f, 0.0f, g);
    CHECK (std::abs (g[5] - 1.0f) < 1e-5f);
    // between L (-30) and C (0): both, the same power
    s::vbapGains (6, -15.0f, 0.0f, g);
    CHECK (std::abs (g[0] - g[2]) < 1e-5f && std::abs (g[0] * g[0] + g[2] * g[2] - 1.0f) < 1e-5f);
    // the LFE never gets a VBAP gain; constant power everywhere on the ring, for every layout
    for (const auto n : { 2, 6, 8, 12 })
        for (float az = -180.0f; az <= 180.0f; az += 7.5f)
        {
            s::vbapGains (n, az, 0.0f, g);
            float power = 0.0f;
            for (const auto v : g)
            {
                CHECK (v >= 0.0f);
                power += v * v;
            }
            CHECK (std::abs (power - 1.0f) < 1e-4f);
            if (n >= 6)
                CHECK (g[3] == 0.0f);
            if (n == 12)
                CHECK (g[8] == 0.0f && g[11] == 0.0f); // (2D: no heights)
        }
    // stereo's back: a fade across the gap, the side the source is on gets more
    s::vbapGains (2, 90.0f, 0.0f, g);
    CHECK (g[1] > g[0]);
    s::vbapGains (2, -90.0f, 0.0f, g);
    CHECK (g[0] > g[1]);
    // spread 1: every ring speaker alike
    s::vbapGains (6, 40.0f, 1.0f, g);
    for (const auto k : { 0, 1, 2, 4, 5 })
        CHECK (std::abs (g[(std::size_t) k] - 1.0f / std::sqrt (5.0f)) < 1e-5f);
    // azimuths wrap
    std::array<float, s::maxChannels> h {};
    s::vbapGains (8, 200.0f, 0.0f, g);
    s::vbapGains (8, -160.0f, 0.0f, h);
    CHECK (g == h);
}

TEST (surround190ya_bed_route_rules)
{
    lynx::MixerTrack t;
    CHECK (t.masterChannel == -1 && t.masterMode == lynx::OutputMode::monoSum);
    CHECK (lynx::masterBedRoute (t, 6).first == -1);
    t.masterChannel = 2;
    CHECK (lynx::masterBedRoute (t, 6).first == 2 && lynx::masterBedRoute (t, 6).second == lynx::OutputMode::monoSum);
    CHECK (lynx::masterBedRoute (t, 2).first == -1); // the layout lacks channel 3: the pair, as always
    t.masterChannel = 0;
    t.masterMode = lynx::OutputMode::stereo; // a stereo route to 1-2 is the default route
    CHECK (lynx::masterBedRoute (t, 6).first == -1);
    t.masterChannel = 5;
    CHECK (lynx::masterBedRoute (t, 6).first == -1); // pair 6-7 past 5.1
    CHECK (lynx::masterBedRoute (t, 8).first == 5);
    t.masterChannel = 1;
    t.masterMode = lynx::OutputMode::monoLeft;
    CHECK (lynx::masterBedRoute (t, 2).first == 1); // mono into R of a stereo Master is allowed
}

namespace
{
// a song whose inserts 1..n take the stereo device input 1-2 (left `a`, right `b`), monitored, through the Master
lynx::Song surroundSong (int inserts)
{
    auto song = lynx::Song::makeDefault();
    song.channels.clear();
    song.playlist.clear();
    song.mixer = lynx::Song::defaultMixer (inserts); // (the Master + inserts 1..n)
    for (int t = 1; t <= inserts; ++t)
    {
        song.mixer[(std::size_t) t].monitor = lynx::InputMonitor::on;
        song.mixer[(std::size_t) t].inputChannel = 0;
    }
    return song;
}
} // namespace

TEST (surround190ya_renderer_bed_fold_and_spread)
{
    auto song = surroundSong (3);
    song.masterChannels = 6;
    song.mixer[1].masterChannel = 2; // C, mono sum
    song.mixer[2].masterChannel = 4; // Ls, left only
    song.mixer[2].masterMode = lynx::OutputMode::monoLeft;
    // insert 3: the Master's pair as always
    auto state = lynx::RackState::build (song, nullptr, 48000.0);
    CHECK (state->masterChannels == 6 && state->bedInputs.size() == 2 && state->mixerInputs[0].size() == 1);
    CHECK (state->bedDelays.size() == 2); // pairs 3-4, 5-6 (no latency: no lines inside)
    for (const auto& d : state->bedDelays)
        CHECK (d == nullptr);

    lynx::RackRenderer renderer;
    renderer.prepare (48000.0, 512);
    lynx::LiveInput input;
    lynx::HardwareOutput hw;
    lynx::MeterBank meters;
    renderer.setLiveInput (&input);
    renderer.setHardwareOutput (&hw);
    std::vector<float> a (256, 0.4f), b (256, 0.2f), l (256), r (256);
    input.channels[0] = a.data();
    input.channels[1] = b.data();
    input.numChannels = 2;

    // no device (an export): folded into the pair (ITU-R BS.775)
    renderer.process (state.get(), false, 0.0, 256, l.data(), r.data(), nullptr, &meters);
    const auto c = 0.5f * (0.4f + 0.2f), ls = 0.4f;
    CHECK (std::abs (l[100] - (0.4f + 0.70710678f * c + 0.70710678f * ls)) < 1e-4f);
    CHECK (std::abs (r[100] - (0.2f + 0.70710678f * c)) < 1e-4f);
    CHECK (meters.bedChannels.load() == 6);
    CHECK (std::abs (meters.takeBedPeak (2) - c) < 1e-4f && std::abs (meters.takeBedPeak (4) - ls) < 1e-4f && meters.takeBedPeak (3) == 0.0f);

    // a device with the outputs, fold off: channels 3… to outputs 3…, the pair keeps insert 3 alone
    hw.active = true;
    hw.masterFold = false;
    std::vector<std::vector<float>> outs (8, std::vector<float> (256, 0.0f));
    std::array<float*, 8> ptrs {};
    for (int k = 0; k < 8; ++k)
        ptrs[(std::size_t) k] = outs[(std::size_t) k].data();
    renderer.process (state.get(), false, 0.0, 256, l.data(), r.data(), nullptr, &meters);
    CHECK (std::abs (l[100] - 0.4f) < 1e-4f && std::abs (r[100] - 0.2f) < 1e-4f);
    hw.drainInto (ptrs.data(), 8, [] (int ch) { return ch; }, 256);
    CHECK (std::abs (outs[2][100] - c) < 1e-4f && std::abs (outs[4][100] - ls) < 1e-4f);
    CHECK (outs[3][100] == 0.0f && outs[5][100] == 0.0f && outs[0][100] == 0.0f && outs[6][100] == 0.0f);

    // the Master's fader (no pan) and mute reach channels 3… too
    song.mixer[0].volume = 0.0f;
    auto quiet = lynx::RackState::build (song, state.get(), 48000.0);
    for (int i = 0; i < 8; ++i) // (past the fader ramp: 0.001 per sample)
    {
        renderer.process (quiet.get(), false, 0.0, 256, l.data(), r.data(), nullptr, &meters);
        for (auto& o : outs)
            std::fill (o.begin(), o.end(), 0.0f);
        hw.drainInto (ptrs.data(), 8, [] (int ch) { return ch; }, 256);
    }
    CHECK (std::abs (outs[2][100]) < 1e-6f && std::abs (l[100]) < 1e-6f);

    // the Master on outputs 3-4: its channels 3… follow it (5, 6, …)
    song.mixer[0].volume = lynx::unityFader;
    song.mixer[0].outputChannel = 2;
    auto moved = lynx::RackState::build (song, quiet.get(), 48000.0);
    CHECK (moved->masterBusFirst == 2);
    for (int i = 0; i < 8; ++i) // (past the fader ramp: 0.001 per sample)
    {
        renderer.process (moved.get(), false, 0.0, 256, l.data(), r.data(), nullptr, &meters);
        for (auto& o : outs)
            std::fill (o.begin(), o.end(), 0.0f);
        hw.drainInto (ptrs.data(), 8, [] (int ch) { return ch; }, 256);
    }
    CHECK (std::abs (outs[4][100] - c) < 1e-4f && std::abs (outs[6][100] - ls) < 1e-4f && std::abs (outs[2][100]) < 1e-6f);

    // fold on again (the switch, or a device without the outputs): nothing to the buses
    hw.masterFold = true;
    renderer.process (moved.get(), false, 0.0, 256, l.data(), r.data(), nullptr, &meters);
    CHECK (hw.written (4) == nullptr);
    hw.clear();
}

TEST (surround190ya_stereo_master_unchanged)
{
    // no setting: the graph is the one before the round (no bed routes, no lines), the output the same samples
    auto song = surroundSong (2);
    auto plain = lynx::RackState::build (song, nullptr, 48000.0);
    CHECK (plain->masterChannels == 2 && plain->bedInputs.empty() && plain->bedDelays.empty() && plain->mixerInputs[0].size() == 2);
    // a stereo route to 1-2 is the default one
    auto same = song;
    same.mixer[1].masterChannel = 0;
    same.mixer[1].masterMode = lynx::OutputMode::stereo;
    auto sameState = lynx::RackState::build (same, nullptr, 48000.0);
    CHECK (sameState->bedInputs.empty() && sameState->mixerInputs[0].size() == 2);

    auto run = [] (const lynx::RackState& st) {
        lynx::RackRenderer renderer;
        renderer.prepare (48000.0, 512);
        lynx::LiveInput input;
        std::vector<float> a (256), b (256), l (256), r (256);
        for (int i = 0; i < 256; ++i)
        {
            a[(std::size_t) i] = std::sin (0.05f * (float) i) * 0.5f;
            b[(std::size_t) i] = std::cos (0.03f * (float) i) * 0.3f;
        }
        input.channels[0] = a.data();
        input.channels[1] = b.data();
        input.numChannels = 2;
        renderer.setLiveInput (&input);
        std::vector<float> out;
        for (int k = 0; k < 4; ++k)
        {
            renderer.process (&st, false, 0.0, 256, l.data(), r.data());
            out.insert (out.end(), l.begin(), l.end());
            out.insert (out.end(), r.begin(), r.end());
        }
        return out;
    };
    CHECK (run (*plain) == run (*sameState));

    // a mono route into L of a stereo Master: the left gets the insert's sum, the right nothing of it
    auto left = song;
    left.mixer[1].masterChannel = 0;
    left.mixer[2].toMaster = false;
    auto leftState = lynx::RackState::build (left, nullptr, 48000.0);
    CHECK (leftState->bedInputs.size() == 1 && leftState->mixerInputs[0].empty());
    const auto out = run (*leftState);
    const auto i = 3 * 512 + 100;
    const auto sum = 0.5f * (std::sin (0.05f * 100.0f) * 0.5f + std::cos (0.03f * 100.0f) * 0.3f);
    CHECK (std::abs (out[(std::size_t) i] - sum) < 1e-4f && std::abs (out[(std::size_t) i + 256]) < 1e-6f);
}

TEST (surround190ya_panner_effect)
{
    namespace s = lynx::surround;
    namespace p = lynx::surround::panner;
    auto slot = lynx::makeEffectSlot (lynx::EffectKind::surroundPanner);
    CHECK (slot.params[p::azimuth] == 0.5f && slot.params[p::layout] == 0.0f && slot.params[p::sendTo] == 0.0f);
    CHECK (std::abs (p::levelGain (slot.params[p::level]) - 1.0f) < 1e-6f);
    CHECK (lynx::formatEffectParam (lynx::EffectKind::surroundPanner, p::layout, 0.0f, 120.0) == "5.1");
    CHECK (lynx::formatEffectParam (lynx::EffectKind::surroundPanner, p::sendTo, 0.0f, 120.0) == "Master");
    CHECK (lynx::formatEffectParam (lynx::EffectKind::surroundPanner, p::sendTo, p::sendToValue (7), 120.0) == "Insert 7");
    CHECK (p::firstInsert (p::sendToValue (513)) == 513);

    s::PannerEffect fx;
    fx.prepare (48000.0);
    auto params = slot.params;
    params[p::azimuth] = (110.0f + 180.0f) / 360.0f; // Rs
    params[p::lfe] = 0.5f;
    std::vector<float> l (64, 0.6f), r (64, 0.2f);
    std::vector<std::vector<float>> feeds (8, std::vector<float> (64, 9.0f));
    for (int k = 0; k < 6; ++k)
        fx.setExtraOutput (k, feeds[(std::size_t) k].data(), nullptr);
    fx.process (l.data(), r.data(), 64, params, 120.0);
    CHECK (std::abs (feeds[5][10] - 0.4f) < 1e-4f && std::abs (feeds[3][10] - 0.2f) < 1e-4f && std::abs (feeds[0][10]) < 1e-4f);
    CHECK (l[10] == 0.0f && r[10] == 0.0f); // the source is heard only through the feeds

    // no outputs (a stereo Master): its own output is the fold-down of the feeds: Rs -> Ro at -3 dB
    std::fill (l.begin(), l.end(), 0.6f);
    std::fill (r.begin(), r.end(), 0.2f);
    fx.process (l.data(), r.data(), 64, params, 120.0);
    CHECK (std::abs (r[63] - 0.4f * 0.70710678f) < 1e-4f && std::abs (l[63]) < 1e-4f);
    // centre: both sides at -3 dB (constant power)
    params[p::azimuth] = 0.5f;
    for (int k = 0; k < 3; ++k)
    {
        std::fill (l.begin(), l.end(), 0.6f);
        std::fill (r.begin(), r.end(), 0.2f);
        fx.process (l.data(), r.data(), 64, params, 120.0);
    }
    CHECK (std::abs (l[63] - 0.4f * 0.70710678f) < 1e-4f && std::abs (r[63] - l[63]) < 1e-6f);

    // the routes: to the Master's channels only when the Master has the layout's channels; to bed inserts when they exist
    auto song = surroundSong (8);
    song.mixer[8].effects.push_back (slot);
    CHECK (lynx::fruitySendsOf (song, 8).empty()); // stereo Master: it folds itself
    song.masterChannels = 6;
    const auto toMaster = lynx::fruitySendsOf (song, 8);
    CHECK (toMaster.size() == 6 && toMaster[0].target == 0 && toMaster[5].output == 5 && toMaster[0].afterSlot);
    auto state = lynx::RackState::build (song, nullptr, 48000.0);
    CHECK (state->bedInputs.size() == 6 && state->bedInputs[4].channel == 4 && state->bedInputs[4].mode == lynx::OutputMode::monoLeft);
    song.mixer[8].effects[0].params[p::layout] = 1.0f; // 7.1 on a 5.1 Master: folds
    CHECK (lynx::fruitySendsOf (song, 8).empty());
    song.mixer[8].effects[0].params[p::layout] = 0.0f;
    song.mixer[8].effects[0].params[p::sendTo] = p::sendToValue (2); // inserts 2..7
    const auto toBed = lynx::fruitySendsOf (song, 8);
    CHECK (toBed.size() == 6 && toBed[0].target == 2 && toBed[5].target == 7);
    song.mixer[8].effects[0].params[p::sendTo] = p::sendToValue (5); // inserts 5..10: 9 and 10 missing
    CHECK (lynx::fruitySendsOf (song, 8).empty());

    // through the renderer: insert 8 (input L 0.6, R 0.2) panned to C on a 5.1 Master, folded with no device
    song.mixer[8].effects[0].params[p::sendTo] = 0.0f;
    for (int t = 1; t <= 7; ++t)
        song.mixer[(std::size_t) t].inputChannel = -1;
    auto panned = lynx::RackState::build (song, nullptr, 48000.0);
    lynx::RackRenderer renderer;
    renderer.prepare (48000.0, 512);
    lynx::LiveInput input;
    lynx::MeterBank meters;
    renderer.setLiveInput (&input);
    std::vector<float> a (256, 0.6f), b (256, 0.2f), ol (256), orr (256);
    input.channels[0] = a.data();
    input.channels[1] = b.data();
    input.numChannels = 2;
    for (int k = 0; k < 3; ++k)
        renderer.process (panned.get(), false, 0.0, 256, ol.data(), orr.data(), nullptr, &meters);
    CHECK (std::abs (meters.takeBedPeak (2) - 0.4f) < 1e-3f && meters.takeBedPeak (0) < 1e-4f);
    CHECK (std::abs (ol[200] - 0.4f * 0.70710678f) < 1e-3f && std::abs (orr[200] - ol[200]) < 1e-5f);
}

TEST (surround190ya_setup_bed_helper)
{
    auto song = surroundSong (8);
    const auto set = lynx::surround::setupBed (song, { 3, 4, 5, 6, 7, 8, 2 }, 6);
    CHECK (set == 6 && song.masterChannels == 6);
    CHECK (song.mixer[3].masterChannel == 0 && song.mixer[8].masterChannel == 5 && song.mixer[2].masterChannel == -1);
    CHECK (song.mixer[6].name == "LFE" && song.mixer[3].name == "L" && song.mixer[8].name == "Rs");
    CHECK (song.mixer[6].colour != 0 && song.mixer[6].colour != song.mixer[3].colour && song.mixer[3].colour == song.mixer[4].colour);
    CHECK (song.vcas.size() == 1 && song.vcas[0].name == "5.1 bed" && song.vcas[0].members == std::vector<int> ({ 3, 4, 5, 6, 7, 8 }));
    CHECK (lynx::surround::setupBed (song, { 3, 4, 5, 6, 7, 8 }, 6) == 6 && song.vcas.size() == 1); // no second VCA
    // a bigger Master stays; a stereo layout does nothing
    song.masterChannels = 12;
    CHECK (lynx::surround::setupBed (song, { 1, 2 }, 6) == 2 && song.masterChannels == 12);
    CHECK (lynx::surround::setupBed (song, { 1, 2 }, 2) == 0);
}

TEST (surround190ya_hardware_export_layout)
{
    auto song = surroundSong (2);
    CHECK (lynx::hardwareExportLayout (song).channels == 2);
    song.masterChannels = 8;
    CHECK (lynx::hardwareExportLayout (song).channels == 8);
    song.mixer[0].outputChannel = 2;
    CHECK (lynx::hardwareExportLayout (song).channels == 10 && lynx::hardwareExportLayout (song).masterFirst == 2);
}

// (the project file round trip and the copy for an older LYNX: the app check, src/Round190yaCheck.inc, which has ProjectFile)
