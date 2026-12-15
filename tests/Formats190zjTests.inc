// Round 190zj (190yz's follow-up for the formats): Live's Utility Bass Mono, and a width / balance its matrix cannot hold,
// import onto LYNX Utility's Live controls (Effects.h utilstage: the stage after the matrix) exactly, with Width, Balance and
// Bass Mono linked (automation, macros, the export's write-back); alsdev::liveUtilityOf reads the stage back. Every other
// Utility imports as before (AlsDevices190bqTests). Uses als190bq:: (AlsDevices190bqTests.inc) and als190cf::linkOf.

namespace formats190zj
{
inline std::string utility (double width, double balance, bool bass, double bassHz, bool phaseL = false, int mode = 1)
{
    using als190bq::flag;
    using als190bq::par;
    return "<StereoGain Id=\"4\"><On><Manual Value=\"true\" /></On>" + flag ("PhaseInvertL", phaseL) + flag ("PhaseInvertR", false) + par ("ChannelMode", mode) +
           par ("StereoWidth", width) + par ("MidSideBalance", 1.0) + als190bq::v ("MidSideBalanceOn", "false") + flag ("Mono", false) + flag ("BassMono", bass) +
           par ("BassMonoFrequency", bassHz) + par ("Balance", balance) + par ("Gain", 1.0) + par ("LegacyGain", 0.0) + flag ("Mute", false) +
           flag ("DcFilter", false) + als190bq::v ("LegacyMode", "false") + "</StereoGain>";
}
} // namespace formats190zj

TEST (formats190zj_live_utility_width_and_balance_beyond_the_matrix_on_the_stage)
{
    using namespace lynx;
    namespace u = utilstage;
    xml::Document doc;
    // 400 % with a balance: the matrix would need 2.5 (before: approximated); now the stage's width and Live's balance law
    const auto t = alsdev::effectFromLiveDevice (als190bq::parse (doc, formats190zj::utility (4.0, -0.5, false, 120.0)));
    CHECK (t && t->notes.approximated.empty() && t->notes.dropped.empty());
    if (! t)
        return;
    const auto& p = t->slot.params;
    CHECK (u::stageUsed (p) && p[(std::size_t) u::width] == u::storedOf (1.0f) && p[(std::size_t) u::liveBalance] == 1.0f
           && p[(std::size_t) u::bassMono] == 0.0f && std::abs (p[1] - 0.25f) < 1e-6);
    // the slot does what Live's device does: M + 4·S / M − 4·S, then the balance gains
    const auto [gl, gr] = alsdev::utilityBalanceGains (-0.5);
    float l[5] { 1.0f, 0.0f, 0.5f, -0.25f, 0.1f }, r[5] { 0.0f, 1.0f, -0.3f, 0.75f, 0.1f };
    const float inL[5] { 1.0f, 0.0f, 0.5f, -0.25f, 0.1f }, inR[5] { 0.0f, 1.0f, -0.3f, 0.75f, 0.1f };
    auto fx = makeEffect (t->slot);
    fx->prepare (48000.0);
    fx->process (l, r, 5, t->slot.params, 120.0);
    double worst = 0.0;
    for (int i = 0; i < 5; ++i)
    {
        const auto m = 0.5 * (inL[i] + inR[i]), s = 0.5 * (inL[i] - inR[i]);
        worst = std::max ({ worst, std::abs ((double) l[i] - (m + 4.0 * s) * gl), std::abs ((double) r[i] - (m - 4.0 * s) * gr) });
    }
    std::printf ("  Live Utility 400 %% / balance -0.5 through the stage: worst %.2e\n", worst);
    CHECK (worst < 1e-5);
    // linked controls and the read-back for the export
    const auto* width = als190cf::linkOf (*t, "StereoWidth");
    const auto* balance = als190cf::linkOf (*t, "Balance");
    CHECK (width != nullptr && balance != nullptr && als190cf::linkOf (*t, "BassMonoFrequency") != nullptr);
    CHECK (width != nullptr && width->param == u::width && width->value (2.0) == u::storedOf (0.5f));
    CHECK (balance != nullptr && balance->param == 1 && std::abs (balance->value (0.5) - 0.75f) < 1e-6);
    const auto back = alsdev::liveUtilityOf (t->slot);
    CHECK (back && std::abs (back->width - 4.0) < 1e-6 && std::abs (back->balance + 0.5) < 1e-6 && ! back->bassMono && back->channelMode == 1);
}

TEST (formats190zj_live_utility_bass_mono_on_the_stage)
{
    using namespace lynx;
    namespace u = utilstage;
    xml::Document doc;
    // Bass Mono at 200 Hz with Phase L (before: Bass Mono dropped): the phase in the matrix (Live's order), Bass Mono on the stage
    const auto t = alsdev::effectFromLiveDevice (als190bq::parse (doc, formats190zj::utility (1.0, 0.0, true, 200.0, true)));
    CHECK (t && t->notes.approximated.empty() && t->notes.dropped.empty());
    if (! t)
        return;
    const auto& p = t->slot.params;
    CHECK (p[(std::size_t) u::bassMono] == 1.0f && std::abs (u::bassHzOf (p[(std::size_t) u::bassHz]) - 200.0) < 0.01
           && p[(std::size_t) u::width] == u::storedOf (0.25f) && p[(std::size_t) u::phaseL] == 0.0f && std::abs (als190bq::utilCoef (p[2]) + 1.0f) < 1e-6);
    // a side tone at 40 Hz goes (mono below 200 Hz), one at 2 kHz stays (without the phase switch, which would make the
    // side tone a mid one)
    const auto plain = alsdev::effectFromLiveDevice (als190bq::parse (doc, formats190zj::utility (1.0, 0.0, true, 200.0)));
    CHECK (plain && plain->slot.params[(std::size_t) u::bassMono] == 1.0f);
    const double fs = 48000.0;
    for (const double hz : { 40.0, 2000.0 })
    {
        if (! plain)
            break;
        std::vector<float> l (24000), r (24000);
        for (std::size_t i = 0; i < l.size(); ++i)
        {
            const auto s = (float) (0.25 * std::sin (2.0 * 3.14159265358979 * hz * (double) i / fs));
            l[i] = s, r[i] = -s;
        }
        auto fx = makeEffect (plain->slot);
        fx->prepare (fs);
        for (std::size_t at = 0; at < l.size(); at += 512)
            fx->process (l.data() + at, r.data() + at, (int) std::min<std::size_t> (512, l.size() - at), plain->slot.params, 120.0);
        double side = 0.0;
        for (std::size_t i = 12000; i < l.size(); ++i)
            side = std::max (side, (double) std::abs (0.5f * (l[i] - r[i])));
        std::printf ("  Bass Mono 200 Hz: a %.0f Hz side tone of 0.25 -> %.4f\n", hz, side);
        CHECK (hz < 100.0 ? side < 0.02 : side > 0.24);
    }
    const auto back = alsdev::liveUtilityOf (t->slot);
    CHECK (back && back->bassMono && std::abs (back->bassHz - 200.0) < 0.01 && back->phaseL && ! back->phaseR && std::abs (back->balance) < 1e-6);
    // the stage's own phase switch (after the matrix) has no exact Live form: not read back
    auto slot = t->slot;
    slot.params[(std::size_t) u::phaseR] = 1.0f;
    CHECK (! alsdev::liveUtilityOf (slot).has_value());
}

TEST (formats190zj_live_utility_that_fits_imports_as_before)
{
    using namespace lynx;
    xml::Document doc;
    // 150 % with a balance fits the matrix: no stage, the balance in the matrix, LYNX's own centred (as before)
    const auto t = alsdev::effectFromLiveDevice (als190bq::parse (doc, formats190zj::utility (1.5, 0.3, false, 120.0)));
    CHECK (t && ! utilstage::stageUsed (t->slot.params) && std::abs (t->slot.params[1] - 0.5f) < 1e-6);
    CHECK (t && als190cf::linkOf (*t, "Balance") == nullptr && als190cf::linkOf (*t, "StereoWidth") == nullptr);
}

TEST (formats190zj_live_utility_stage_edits_go_back_into_live_s_device)
{
    using namespace lynx;
    namespace u = utilstage;
    // Bass Mono at 200 Hz, width 100 %: imported onto the stage; edited in LYNX to 200 % and 300 Hz, the .als export writes
    // Live's Width and Bass Mono frequency back into the device it came from (190xe's liveOrigin, through the links)
    const auto song = als190xe::load (als190xe::deviceSet (formats190zj::utility (1.0, 0.0, true, 200.0), ""));
    CHECK (song.has_value());
    if (! song)
        return;
    int insert = -1;
    for (std::size_t m = 0; m < song->mixer.size(); ++m)
        for (const auto& fx : song->mixer[m].effects)
            if (fx.kind == EffectKind::utility && ! fx.liveOrigin.empty())
                insert = (int) m;
    CHECK (insert > 0);
    if (insert <= 0)
        return;
    auto edited = *song;
    auto& slot = edited.mixer[(std::size_t) insert].effects.front();
    CHECK (slot.params[(std::size_t) u::width] == u::storedOf (0.25f) && slot.params[(std::size_t) u::bassMono] == 1.0f);
    slot.params[(std::size_t) u::width] = u::storedOf (0.5f);
    slot.params[(std::size_t) u::bassHz] = u::storedOf (u::bassKnobOfHz (300.0));
    const auto out = exportAls (edited);
    double width = 0.0, hz = 0.0, bass = 0.0;
    CHECK (als190xe::exportedDevice (out.xml, "StereoGain", "StereoWidth", width) && std::abs (width - 2.0) < 1e-3);
    CHECK (als190xe::exportedDevice (out.xml, "StereoGain", "BassMonoFrequency", hz) && std::abs (hz - 300.0) < 0.5);
    CHECK (als190xe::exportedDevice (out.xml, "StereoGain", "BassMono", bass));
    CHECK (std::none_of (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("no counterpart") != std::string::npos; }));
    std::printf ("  Utility stage edits exported: Width %.4f, Bass Mono %.2f Hz\n", width, hz);
}

// Round 190zj (owner decision R2 a, sub-round fxui's face): an .als EQ Three lands on Prism Multiband with its Live EQ Three
// face on and Live's band switches as the face's kill keys (a band off, or at Live's floor, = killed); the sound as before
TEST (formats190zj_live_eq_three_opens_on_its_face_with_the_kills)
{
    using namespace lynx;
    namespace pr = dyn::prism;
    const auto all = als190ed::translate (als190ed::eqThree (0.501187, 1.412538, 1.0, true, true, true));
    const auto killed = als190ed::translate (als190ed::eqThree (1.0, 1.0, 0.000316227757, false, true, true));
    CHECK (all.has_value() && killed.has_value());
    if (! all || ! killed)
        return;
    const auto at = [] (const alsdev::Translated& t, int k) { return t.slot.params[(std::size_t) k]; };
    CHECK (at (*all, pr::eqThreeFace) == 1.0f && at (*all, pr::eqThreeKill0) == 0.0f && at (*all, pr::eqThreeKill0 + 1) == 0.0f
           && at (*all, pr::eqThreeKill0 + 2) == 0.0f);
    // Low off, High at Live's floor: L and H killed, M sounds; the solos (what plays) as before the face
    CHECK (at (*killed, pr::eqThreeFace) == 1.0f && at (*killed, pr::eqThreeKill0) == 1.0f && at (*killed, pr::eqThreeKill0 + 1) == 0.0f
           && at (*killed, pr::eqThreeKill0 + 2) == 1.0f);
    CHECK (at (*killed, pr::param (1, pr::fSolo)) == 1.0f && at (*killed, pr::param (0, pr::fSolo)) == 0.0f);
    // through a whole .als import: the mixer slot keeps the face and the kills
    const auto song = als190xe::load (als190xe::deviceSet (als190ed::eqThree (1.0, 1.0, 1.0, true, false, true), ""));
    CHECK (song.has_value());
    if (! song)
        return;
    const EffectSlot* prism = nullptr;
    for (const auto& m : song->mixer)
        for (const auto& fx : m.effects)
            if (fx.kind == EffectKind::prismMultiband)
                prism = &fx;
    CHECK (prism != nullptr && prism->params[(std::size_t) pr::eqThreeFace] == 1.0f && prism->params[(std::size_t) (pr::eqThreeKill0 + 1)] == 1.0f
           && prism->params[(std::size_t) pr::eqThreeKill0] == 0.0f);
}
