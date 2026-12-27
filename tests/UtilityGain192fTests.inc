// Round 192f: an .als set's Utility whose Gain a macro or an envelope moves plays Live's level, whatever the Gain's stored
// value says (Live's Patience demo stores -240 dB under a macro at 127 = 0 dB: 0.1.35 played its rain at -24 dB).

namespace utilgain192f
{
using als175a::v;
using als190ug::fe;
constexpr double silent = -240.0;
inline double gainOf (double db) { return std::pow (10.0, db / 20.0); }
inline double plays (const lynx::EffectSlot& fx) { return fx.params[0] <= 0.0f ? -INFINITY : (fx.params[0] - 0.5) * 48.0 + lynx::utilityWideDb (fx.params[6]); }
inline bool near (double a, double b) { return std::abs (a - b) < 0.01; }

// a Utility with the stored gain; `mapping`: a macro mapping on its Gain. Its Gain's automation target is 700
inline std::string utility (double stored, const std::string& mapping = {})
{
    char text[64];
    std::snprintf (text, sizeof (text), "%.12g", stored);
    using als190bq::flag;
    using als190bq::par;
    return "<StereoGain Id=\"3\">" + als190cf::on() + v ("UserName", "") + "<Gain>" + mapping + "<Manual Value=\"" + text + "\" /><AutomationTarget Id=\"700\" /></Gain>" +
           par ("StereoWidth", 1.0) + par ("Balance", 0.0) + flag ("Mute", false) + flag ("BassMono", false) + flag ("ChannelMode", false) + v ("LegacyMode", "false") + "</StereoGain>";
}
inline std::string envelope (int target, const std::string& events)
{
    return "<AutomationEnvelope Id=\"0\"><EnvelopeTarget>" + v ("PointeeId", std::to_string (target)) + "</EnvelopeTarget><Automation><Events>" + events +
           "</Events></Automation></AutomationEnvelope>";
}
inline const lynx::EffectSlot* first (const lynx::Song& song, lynx::EffectKind kind, int* insert = nullptr)
{
    for (std::size_t m = 0; m < song.mixer.size(); ++m)
        for (const auto& fx : song.mixer[m].effects)
            if (fx.kind == kind)
            {
                if (insert != nullptr)
                    *insert = (int) m;
                return &fx;
            }
    return nullptr;
}
// what the Utility in a rack plays with its macro at `stands` (as imported), at 0 and at 127
struct Levels
{
    double now = 1000.0, bottom = 1000.0, top = 1000.0;
};
inline Levels underMacro (double stored, double low, double high, int stands, const std::string& envelopes = {})
{
    using namespace lynx;
    auto macros = als190cf::macros ({ "Gain" }, { stands });
    const auto at = macros.find ("</MacroControls.0>");
    macros.insert (at, "<AutomationTarget Id=\"710\" />");
    const auto rack = "<AudioEffectGroupDevice Id=\"5\">" + als190cf::on() + v ("UserName", "Rain") + "<Branches><AudioEffectBranch Id=\"0\"><Name>" + v ("EffectiveName", "a") +
                      v ("UserName", "") + "</Name>" + v ("IsSoloed", "false") + "<DeviceChain><AudioToAudioDeviceChain><Devices>" +
                      utility (stored, als190cf::mapped (0, low, high)) + "</Devices></AudioToAudioDeviceChain></DeviceChain>" +
                      als190cf::range ("BranchSelectorRange", 0, 127, 0, 127) + als190cf::branchMixer (1.0, 0.0) + "</AudioEffectBranch></Branches>" + macros +
                      "</AudioEffectGroupDevice>";
    Levels levels;
    const auto song = als190xe::load (als190xe::deviceSet (rack, envelopes));
    const auto* fx = song ? first (*song, EffectKind::patcher) : nullptr;
    CHECK (fx != nullptr);
    if (fx == nullptr)
        return levels;
    auto doc = fx->patcher;
    const auto level = [&doc] {
        for (const auto& n : doc.nodes)
            if (! n.generator && n.effect.kind == EffectKind::utility)
                return plays (n.effect);
        return 1000.0;
    };
    levels.now = level();
    rack::setMacro (doc, 0, 0.0f);
    levels.bottom = level();
    rack::setMacro (doc, 0, 127.0f);
    levels.top = level();
    return levels;
}
// the values an envelope on the Utility's Gain plays, in dB
inline std::vector<double> automated (double stored, const std::vector<double>& gains, lynx::Song* imported = nullptr)
{
    using namespace lynx;
    std::string events;
    for (std::size_t i = 0; i < gains.size(); ++i)
        events += "<FloatEvent Id=\"0\" Time=\"" + std::to_string (i == 0 ? -63072000.0 : (double) i) + "\" Value=\"" + als190bq::num (gains[i]) + "\" />";
    const auto song = als190xe::load (als190xe::deviceSet (utility (stored), envelope (700, events)));
    std::vector<double> levels;
    const auto* fx = song ? first (*song, EffectKind::utility) : nullptr;
    CHECK (fx != nullptr);
    if (fx == nullptr)
        return levels;
    for (const auto& a : song->automations)
        if (a.target.kind == AutomationTargetKind::effectParam && a.target.param == 0)
            for (const auto& p : a.points)
            {
                auto at = *fx;
                at.params[0] = p.value;
                levels.push_back (plays (at));
            }
    if (imported != nullptr)
        *imported = *song;
    return levels;
}
} // namespace utilgain192f

TEST (als192f_a_macro_on_utilitys_gain_plays_its_own_level)
{
    using namespace utilgain192f;
    // Patience: silence … 0 dB, the macro open, an old value stored
    const auto rain = underMacro (gainOf (silent), 0.0, 1.0, 127);
    std::printf ("  rain: %.2f dB (0.1.35: -24)\n", rain.now);
    CHECK (near (rain.now, 0.0) && near (rain.top, 0.0) && rain.bottom == -INFINITY);
    // above +24 dB: 0 … +35 dB fits the knob's 48 dB, both ends are right
    const auto high = underMacro (1.0, 1.0, gainOf (35.0), 127);
    std::printf ("  0 ... +35 dB: %.2f ... %.2f dB\n", high.bottom, high.top);
    CHECK (near (high.now, 35.0) && near (high.top, 35.0) && near (high.bottom, 0.0));
    // wholly below -24 dB: both ends are right
    const auto low = underMacro (1.0, gainOf (-60.0), gainOf (-30.0), 127);
    std::printf ("  -60 ... -30 dB: %.2f ... %.2f dB\n", low.bottom, low.top);
    CHECK (near (low.now, -30.0) && near (low.top, -30.0) && near (low.bottom, -60.0));
    // turned round (Live lets Min lie above Max)
    CHECK (near (underMacro (gainOf (silent), 1.0, 0.0, 0).now, 0.0));
}

// Live's default range for a mapped Gain, silence … +35 dB, is wider than the knob: right where the macro stands
TEST (als192f_a_macro_over_the_whole_gain_is_right_where_it_stands)
{
    using namespace utilgain192f;
    for (const int stands : { 16, 32, 64, 100, 127 })
        for (const double stored : { silent, 0.0 })
        {
            const auto live = lynx::livefader::utilityGainDb (stands / 127.0);
            const auto got = underMacro (gainOf (stored), 0.0, gainOf (35.0), stands);
            std::printf ("  macro %d, stored %.0f dB: Live %.2f, LYNX %.2f, at the top %.2f dB\n", stands, stored, live, got.now, got.top);
            CHECK (near (got.now, live) && got.top > -0.01);
        }
    // the macro is automated up to 127: its loudest point is right, wherever it stood when the set was saved
    CHECK (near (underMacro (gainOf (silent), 0.0, gainOf (35.0), 10, envelope (710, fe (-63072000.0, 20.0) + fe (4.0, 127.0))).top, 35.0));
}

TEST (als192f_automation_of_utilitys_gain_plays_its_own_level)
{
    using namespace utilgain192f;
    const auto check = [] (const char* what, double stored, const std::vector<double>& db) {
        std::vector<double> gains;
        for (const auto d : db)
            gains.push_back (gainOf (d));
        const auto got = automated (stored, gains);
        CHECK (got.size() == db.size());
        for (std::size_t i = 0; i < std::min (got.size(), db.size()); ++i)
        {
            std::printf ("  %s: Live %.1f dB, LYNX %.2f dB\n", what, db[i], got[i]);
            CHECK (near (got[i], db[i]));
        }
    };
    check ("an old value stored", gainOf (silent), { -20.0, 0.0, -6.0 });
    check ("above +24 dB", 1.0, { 0.0, 35.0, 12.0 });
    check ("wholly below -24 dB", 1.0, { -60.0, -30.0, -48.0 });
}

// a MIDI clip's envelope on the Gain: between the clips the stored value plays, so it counts as well
TEST (als192f_a_clips_envelope_on_utilitys_gain)
{
    using namespace lynx;
    using namespace utilgain192f;
    const auto lanes = [] (double stored, double from, double to) {
        auto set = als190xe::deviceSet (utility (stored), {});
        const auto at = set.find ("<Notes><KeyTracks>");
        set.insert (at, "<Envelopes><Envelopes>" + als190ug::clipEnvelope (700, fe (0.0, from) + fe (2.0, to)) + "</Envelopes></Envelopes>");
        const auto song = als190xe::load (set);
        double loudest = -INFINITY;
        const auto* fx = song ? first (*song, EffectKind::utility) : nullptr;
        CHECK (fx != nullptr);
        if (fx != nullptr)
            for (const auto& p : song->patterns)
                for (const auto& lane : p.events)
                    if (lane.target.kind == AutomationTargetKind::effectParam && lane.target.param == 0)
                        for (const auto& e : lane.events)
                        {
                            auto then = *fx;
                            then.params[0] = e.value;
                            loudest = std::max (loudest, plays (then));
                        }
        return std::pair (loudest, fx != nullptr ? plays (*fx) : 1000.0);
    };
    const auto a = lanes (gainOf (silent), 0.1, 1.0);
    std::printf ("  clip up to 0 dB over a stored -240 dB: %.2f dB\n", a.first);
    CHECK (near (a.first, 0.0));
    const auto b = lanes (gainOf (30.0), 0.1, 1.0);
    std::printf ("  clip up to 0 dB over a stored +30 dB: %.2f dB, outside it %.2f dB\n", b.first, b.second);
    CHECK (near (b.first, 0.0) && near (b.second, 30.0));
}

// nothing moves the Gain: the translation as it was, bit for bit
TEST (als192f_an_unmoved_utility_is_as_before)
{
    using namespace lynx;
    using namespace utilgain192f;
    for (const double db : { -240.0, -60.0, -30.0, -24.0, -6.0, 0.0, 24.0, 35.0 })
    {
        const auto song = als190xe::load (als190xe::deviceSet (utility (gainOf (db)), {}));
        const auto* fx = song ? first (*song, EffectKind::utility) : nullptr;
        const auto plain = als190cf::translate (utility (gainOf (db)));
        CHECK (fx != nullptr && plain.has_value());
        if (fx == nullptr || ! plain)
            continue;
        CHECK (fx->params == plain->slot.params);
        CHECK (near (plays (*fx), std::max (db, -72.0)));
        std::printf ("  unmoved %.0f dB:", db); // (the round's script compares these lines with the build before)
        for (const auto x : fx->params)
            std::printf (" %a", (double) x);
        // to Live and back: the same stored gain, the same settings
        const auto out = exportAls (*song);
        double gain = -1.0;
        CHECK (als190xe::exportedDevice (out.xml, "StereoGain", "Gain", gain));
        std::printf (" | to Live %.12g\n", gain);
        CHECK (std::abs (gain - gainOf (db)) <= 1.0e-9 * gainOf (db));
        const auto again = importAls (std::vector<std::uint8_t> (out.bytes.begin(), out.bytes.end()));
        const auto* back = again ? first (*again, EffectKind::utility) : nullptr;
        CHECK (back != nullptr && back->params == fx->params);
    }
}

// and back to Live: the envelope and an edited gain come out as Live's own values (the export uses the slot's own law)
TEST (als192f_a_moved_utility_goes_back_to_live)
{
    using namespace lynx;
    using namespace utilgain192f;
    Song song;
    (void) automated (gainOf (silent), { 0.1, 1.0, 0.5 }, &song);
    const auto valuesOf = [] (const std::string& text) {
        std::vector<double> values;
        xml::Document doc;
        CHECK (doc.parse (text));
        std::string pointee;
        double manual = 0.0;
        CHECK (als190xe::exportedDevice (text, "StereoGain", "Gain", manual, &pointee));
        for (const auto& t : doc.root().path ("LiveSet/Tracks").children())
            for (const auto& e : t.path ("AutomationEnvelopes/Envelopes").children ("AutomationEnvelope"))
                if (e.value ("EnvelopeTarget/PointeeId") == pointee)
                    for (const auto& x : e.path ("Automation/Events").children())
                        values.push_back (std::stod (x.attr ("Value")));
        return values;
    };
    const auto values = valuesOf (exportAls (song).xml);
    CHECK (! values.empty());
    if (! values.empty())
    {
        const auto [lo, hi] = std::minmax_element (values.begin(), values.end());
        std::printf ("  the exported envelope: %.4f ... %.4f\n", *lo, *hi);
        CHECK (std::abs (*lo - 0.1) < 0.002 && std::abs (*hi - 1.0) < 0.002);
    }
    int insert = -1;
    CHECK (first (song, EffectKind::utility, &insert) != nullptr);
    if (insert >= 0)
    {
        for (auto& fx : song.mixer[(std::size_t) insert].effects)
            if (fx.kind == EffectKind::utility)
                fx.params[0] = (float) ((-12.0 + 24.0) / 48.0);
        double gain = 0.0;
        CHECK (als190xe::exportedDevice (exportAls (song).xml, "StereoGain", "Gain", gain) && std::abs (20.0 * std::log10 (gain) + 12.0) < 0.05);
    }
}
