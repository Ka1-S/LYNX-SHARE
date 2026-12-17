// Round 190zu-C (0.1.35 engine part 10, 190zq's owner decisions 9 / 11 / 12): Live's sidechain tap points (Pre FX / Post FX /
// Post Mixer) and the mono sidechain, export dither kinds (Rectangular, a psychoacoustic F-weighted shaper), the dB pan laws
// after FL's two. Every default keeps the old bits (no new field, no new tap, the same dither and matrix).

#include "core/AlsDevices.h"
#include "core/AutoSampler.h"
#include "core/Dither.h"
#include "core/FlLoopTuner.h"
#include "core/ExportOptions.h"
#include "core/XmlLite.h"

namespace dec190zuc
{
// two samplers playing the tone: channel 0 on insert 1 (the sidechain source; it does not reach the Master unless
// `heard`), channel 1 on insert 2 with a hard compressor keyed from insert 1 at `tap`; insert 1 has `sourceFx` (a
// Distortion: Post FX differs from Pre FX) and its fader at `sourceFader`
inline lynx::Song keyed (lynx::EffectSlot::SideTap tap, bool mono = false, float sourceFader = lynx::unityFader, bool sourceFx = false,
                         bool heard = false, bool muted = false)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.bpm = 120.0;
    auto a = issue311::sampler();
    a.name = "Key";
    a.mixerTrack = 1;
    auto b = issue311::sampler();
    b.name = "Pad";
    b.mixerTrack = 2;
    s.channels = { a, b };
    s.patterns.resize (1);
    const auto step = (std::int64_t) ticksPerStep;
    for (int k = 0; k < 4; ++k)
    {
        s.patterns[0].notes.push_back ({ (std::int64_t) k * 4 * step, 2 * step, 0, 60, 1.0f });
        s.patterns[0].notes.push_back ({ (std::int64_t) k * 4 * step, 4 * step, 1, 57, 0.9f });
    }
    s.patterns[0].sortNotes();
    s.patterns[0].lengthTicks = 16 * step;
    Clip clip;
    clip.pattern = 0;
    clip.length = 16 * step;
    s.playlist = { clip };
    while (s.mixer.size() < 3)
        s.mixer.push_back (MixerTrack {});
    s.mixer[1].toMaster = heard;
    s.mixer[1].volume = sourceFader;
    s.mixer[1].muted = muted;
    if (sourceFx)
    {
        EffectSlot drive;
        drive.kind = EffectKind::distortion;
        s.mixer[1].effects.push_back (drive);
    }
    auto comp = makeEffectSlot (EffectKind::compressor);
    comp.sidechain = 1;
    comp.sideTap = tap;
    comp.sideMono = mono;
    comp.params[0] = 0.1f; // (a low threshold and a high ratio: the ducking is heard)
    comp.params[1] = 0.8f;
    s.mixer[2].effects.push_back (comp);
    return s;
}

inline bool same (const issue311::Rendered& a, const issue311::Rendered& b) { return a.left == b.left && a.right == b.right; }
} // namespace dec190zuc

// Pre FX = the source insert's input, Post FX = after its slots, Post Mixer (FL's, the default) = after its fader; each
// shown by a pair that must be the same bits, and the taps are heard (they duck the pad)
TEST (dec190zuc_sidechain_tap_points_render_as_defined)
{
    using namespace lynx;
    using Tap = EffectSlot::SideTap;
    using dec190zuc::keyed;
    using dec190zuc::same;
    const auto render = [] (const Song& s) { return issue311::render (s, 2.0); };
    // the reference: Post Mixer of a source at unity with no effect
    const auto unity = render (keyed (Tap::postMixer));
    auto none = keyed (Tap::postMixer);
    none.mixer[2].effects[0].sidechain = -1;
    const auto unkeyed = render (none);
    std::printf ("  keyed vs unkeyed (the key is heard): %.4f\n", issue311::change (unity, unkeyed));
    CHECK (issue311::change (unity, unkeyed) > 1.0e-3);
    // Pre FX: the fader and the source's effect change nothing
    CHECK (same (render (keyed (Tap::preFx, false, 0.2f, true)), unity));
    // Post FX: the fader changes nothing, the effect does
    const auto postFx = render (keyed (Tap::postFx, false, 0.2f, true));
    CHECK (same (postFx, render (keyed (Tap::postMixer, false, unityFader, true))));
    CHECK (issue311::change (postFx, unity) > 1.0e-4);
    // Post Mixer follows the fader (FL's tap): a source at 0.2 ducks less
    CHECK (issue311::change (render (keyed (Tap::postMixer, false, 0.2f)), unity) > 1.0e-4);
    // a muted source: every tap is silent (as a source whose fader is down, Post Mixer)
    const auto silentKey = render (keyed (Tap::postMixer, false, 0.0f));
    CHECK (issue311::change (silentKey, unity) > 1.0e-3);
    for (const auto tap : { Tap::postMixer, Tap::preFx, Tap::postFx })
        CHECK (same (render (keyed (tap, false, unityFader, false, false, true)), silentKey));
    // a source that is also heard on the Master: the tap does not change what it sends
    CHECK (issue311::change (render (keyed (Tap::preFx, false, 0.2f, true, true)), render (keyed (Tap::preFx, false, 0.2f, true))) > 1.0e-4);
}

// The mono sidechain: (L + R) / 2 on both sides; the tone is stereo (its sides decay apart), so the ducking moves
TEST (dec190zuc_mono_sidechain)
{
    using namespace lynx;
    using Tap = EffectSlot::SideTap;
    float out[8] {};
    const float l[4] { 1.0f, 0.5f, -1.0f, 0.0f }, r[4] { 0.0f, 0.5f, 1.0f, 0.25f };
    const auto [ml, mr] = monoSidechain (l, r, out, 4);
    CHECK (ml == mr && ml[0] == 0.5f && ml[1] == 0.5f && ml[2] == 0.0f && ml[3] == 0.125f);
    const auto stereo = issue311::render (dec190zuc::keyed (Tap::postMixer), 2.0);
    const auto mono = issue311::render (dec190zuc::keyed (Tap::postMixer, true), 2.0);
    std::printf ("  mono vs stereo sidechain: %.5f\n", issue311::change (mono, stereo));
    CHECK (issue311::change (mono, stereo) > 1.0e-6);
    CHECK (dec190zuc::same (issue311::render (dec190zuc::keyed (Tap::preFx, true, 0.2f, true), 2.0), mono)); // (with a tap too)
}

// The default makes no tap (an old song's taps and sound stay as they were); a tap is one more send tap. (The .lynx fields:
// LYNX --dec190zuctest, src/Decision190zuCCheck.inc: this test binary has no project writer.)
TEST (dec190zuc_sidechain_tap_default_makes_no_tap)
{
    using namespace lynx;
    using Tap = EffectSlot::SideTap;
    const auto plain = dec190zuc::keyed (Tap::postMixer);
    const auto state = RackState::build (plain, nullptr, 44100.0, [] (const std::string&) { return issue311::tone(); });
    CHECK (state->sidePreFxTap.empty() && state->sidePostFxTap.empty() && state->sideMono.empty() && state->sendTaps.empty());
    for (const auto tap : { Tap::preFx, Tap::postFx })
    {
        const auto s = dec190zuc::keyed (tap, true);
        const auto st = RackState::build (s, nullptr, 44100.0, [] (const std::string&) { return issue311::tone(); });
        CHECK (st->sendTaps.size() == 1 && st->sideTapOf (s.mixer[2].effects[0]) == 0 && st->sideMonoBuffer (2, 0) != nullptr);
    }
}

// Live's tap names [DATA: real sets, "TrackOut" = Post Mixer, "PreFxOut" = Pre FX, "PostFxOut" = Post FX]: the import reads
// them (before, only the never-written "PostMixerOut" counted as Live's post-fader tap); the export writes the source's new
// track Id and the tap; a second import reads the same tap
TEST (dec190zuc_als_sidechain_tap_round_trip)
{
    using namespace lynx;
    using Tap = EffectSlot::SideTap;
    using als190bq::flag;
    using als190bq::par;
    for (const auto& [target, tap] : { std::pair<std::string, Tap> { "TrackOut", Tap::postMixer }, { "PreFxOut", Tap::preFx }, { "PostFxOut", Tap::postFx } })
    {
        const auto comp = "<Compressor2 Id=\"2\"><On><Manual Value=\"true\" /></On>" + par ("Threshold", 0.1) + par ("Ratio", 4.0) + par ("Attack", 10.0) +
                          par ("Release", 100.0) + par ("Gain", 0.0) + par ("DryWet", 1.0) + par ("Model", 0) + par ("Knee", 6.0) + par ("LookAhead", 0) +
                          "<SideChain>" + flag ("OnOff", true) + "<RoutedInput><Routable>" + als190bq::v ("Target", "AudioIn/Track.20/" + target) +
                          als190bq::v ("UpperDisplayString", "Bus") + als190bq::v ("LowerDisplayString", "?") + "</Routable>" + par ("Volume", 1.0) +
                          "</RoutedInput>" + par ("DryWet", 1.0) + "</SideChain></Compressor2>";
        // the translator
        {
            xml::Document doc;
            const auto t = alsdev::effectFromLiveDevice (als190bq::parse (doc, comp));
            CHECK (t && t->side.on && t->side.trackId == 20 && ! t->side.otherTap && t->side.tap == (std::uint8_t) tap);
        }
        // the set: Keys (the compressor, keyed from Bus); both MIDI tracks play a note (a track with no channel is not exported)
        const auto track = [] (int id, const std::string& name, const std::string& devices) {
            using namespace als175a;
            return "<MidiTrack Id=\"" + std::to_string (id) + "\">" + als175a::name (name) + v ("TrackGroupId", "-1") + "<DeviceChain>" + mixer (id * 10, 1.0, 0.0, true) +
                   "<AudioOutputRouting>" + v ("Target", "AudioOut/Main") + "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events>" +
                   "<MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0") + v ("CurrentEnd", "4") + als190ug::loop (0, 4, false) +
                   "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + midiNote (0, 1, 100) + "</Notes>" + v ("MidiKey", "60") +
                   "</KeyTrack></KeyTracks></Notes></MidiClip></Events></ArrangerAutomation></ClipTimeable></MainSequencer><DeviceChain><Devices>" + devices +
                   "</Devices></DeviceChain></DeviceChain></MidiTrack>";
        };
        const auto setText = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>"
                             + track (10, "Keys", comp) + track (20, "Bus", "") + "</Tracks><MainTrack><DeviceChain>"
                             + als175a::mixer (900, 1.0, 0.0, true, {}, "<Tempo><Manual Value=\"120\" /></Tempo><TimeSignature><Manual Value=\"201\" /></TimeSignature>")
                             + "</DeviceChain></MainTrack><Scenes /></LiveSet>\n</Ableton>\n";
        const auto song = als190xe::load (setText);
        CHECK (song.has_value());
        if (! song)
            continue;
        int keys = -1, bus = -1;
        for (std::size_t m = 1; m < song->mixer.size(); ++m)
            (song->mixer[m].name == "Bus" ? bus : keys) = (int) m;
        CHECK (keys > 0 && bus > 0 && ! song->mixer[(std::size_t) keys].effects.empty());
        if (keys <= 0 || bus <= 0 || song->mixer[(std::size_t) keys].effects.empty())
            continue;
        const auto& slot = song->mixer[(std::size_t) keys].effects.front();
        CHECK (slot.sidechain == bus && slot.sideTap == tap && ! slot.liveOrigin.empty());
        const auto out = exportAls (*song);
        xml::Document doc;
        CHECK (doc.parse (out.xml));
        std::string written, lower;
        int busId = -1;
        for (const auto& t : doc.root().path ("LiveSet/Tracks").children())
        {
            if (t.path ("Name/EffectiveName").attr ("Value") == "Bus" || t.path ("Name/UserName").attr ("Value") == "Bus")
                busId = std::atoi (t.attr ("Id").c_str());
            for (const auto& d : t.path ("DeviceChain/DeviceChain/Devices").children())
                if (d.name() == "Compressor2")
                {
                    written = d.value ("SideChain/RoutedInput/Routable/Target");
                    lower = d.value ("SideChain/RoutedInput/Routable/LowerDisplayString");
                }
        }
        std::printf ("  %s: exported %s (%s), Bus Id %d\n", target.c_str(), written.c_str(), lower.c_str(), busId);
        CHECK (busId > 0 && written == "AudioIn/Track." + std::to_string (busId) + "/" + target);
        CHECK (lower == alsdev::liveSideTapText ((std::uint8_t) tap));
        const auto again = als190xe::load (out.xml);
        CHECK (again.has_value());
        if (again)
        {
            bool found = false;
            for (const auto& m : again->mixer)
                for (const auto& fx : m.effects)
                    if (fx.sidechain > 0)
                    {
                        found = true;
                        CHECK (fx.sideTap == tap && again->mixer[(std::size_t) fx.sidechain].name == "Bus");
                    }
            CHECK (found);
        }
    }
}

// --- dither (E-dither ce698a) ----------------------------------------------------------------------------------------

namespace dec190zuc
{
// `seconds` of a −60 dBFS 1 kHz sine (low enough that the dither noise dominates) through a dither, returns the error
inline std::vector<double> ditherError (lynx::DitherKind kind, int bits, double rate = 44100.0, int n = 1 << 16)
{
    lynx::Dither d (bits, kind, rate);
    std::vector<float> x ((std::size_t) n);
    for (int i = 0; i < n; ++i)
        x[(std::size_t) i] = (float) (0.001 * std::sin (2.0 * 3.141592653589793 * 1000.0 * i / rate));
    auto y = x;
    for (int i = 0; i < n; i += 512)
        d.process (y.data() + i, std::min (512, n - i), 0);
    std::vector<double> e ((std::size_t) n);
    for (int i = 0; i < n; ++i)
        e[(std::size_t) i] = ((double) y[(std::size_t) i] - (double) d.writerBias()) - (double) x[(std::size_t) i];
    return e;
}
// the error's power in a band (DFT by Goertzel over a few bins: enough for a shape check), relative to a flat 1 LSB² / Nyquist
inline double bandPower (const std::vector<double>& e, double rate, double lo, double hi)
{
    const auto n = (int) e.size();
    double sum = 0.0;
    int bins = 0;
    for (double f = lo; f < hi; f += (hi - lo) / 16.0)
    {
        const auto w = 2.0 * 3.141592653589793 * f / rate;
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i)
        {
            re += e[(std::size_t) i] * std::cos (w * i);
            im -= e[(std::size_t) i] * std::sin (w * i);
        }
        sum += (re * re + im * im) / n;
        ++bins;
    }
    return sum / bins;
}
} // namespace dec190zuc

TEST (dec190zuc_dither_kinds)
{
    using namespace lynx;
    // TPDF keeps its bits, and shaped at 24 bit (FL never dithers 24 bit): the kind constructor's = the bool constructor's
    for (const auto shaped : { false, true })
        for (const auto bits : { 16, 24 })
        {
            if (shaped && bits == 16)
                continue; // (FL's own law since round 190zu-C: below)
            Dither a (bits, shaped), b (bits, shaped ? DitherKind::shaped : DitherKind::tpdf, 44100.0);
            std::vector<float> x (4096), y;
            for (std::size_t i = 0; i < x.size(); ++i)
                x[i] = (float) (0.3 * std::sin (0.01 * (double) i)) * (i > 3000 ? 0.0f : 1.0f);
            y = x;
            a.process (x.data(), 4096, 0);
            b.process (y.data(), 4096, 0);
            CHECK (x == y);
        }
    // the settings: the two new modes are export modes (kinds 2, 3), kept by the export settings
    CHECK (exportopts::ditherKindOf (exportopts::DitherMode::rectangular) == (int) DitherKind::rectangular);
    CHECK (exportopts::ditherKindOf (exportopts::DitherMode::psycho) == (int) DitherKind::psycho);
    CHECK (exportopts::ditherKindOf (exportopts::DitherMode::none) == -1);
    // every output sits on the 16-bit grid (+ the writer's half-LSB bias); digital silence stays exact
    for (const auto kind : { DitherKind::rectangular, DitherKind::psycho })
    {
        Dither d (16, kind, 44100.0);
        std::vector<float> x (2048, 0.0f);
        for (int i = 0; i < 1024; ++i)
            x[(std::size_t) i] = 0.25f * (float) std::sin (0.05 * i);
        d.process (x.data(), 2048, 0);
        bool grid = true, quiet = true;
        for (int i = 0; i < 2048; ++i)
        {
            const auto k = ((double) x[(std::size_t) i] - (double) d.writerBias()) * 32768.0;
            grid = grid && std::abs (k - std::round (k)) < 1.0e-3;
            if (i >= 1024 + Dither::blankAfter)
                quiet = quiet && x[(std::size_t) i] == d.writerBias();
        }
        CHECK (grid && quiet);
    }
    // rectangular: ±½ LSB uniform before rounding: the error's power ≈ 1/12 + 1/12 LSB² (flat)
    {
        const auto e = dec190zuc::ditherError (DitherKind::rectangular, 16);
        double p = 0.0;
        for (const auto v : e)
            p += v * v;
        p = p / (double) e.size() * 32768.0 * 32768.0;
        std::printf ("  rectangular: error power %.4f LSB^2 (1/6 = 0.1667)\n", p);
        CHECK (p > 0.14 && p < 0.19);
    }
    // psycho: the noise leaves 2-5 kHz for the top octave (Wannamaker's F-weighted shape), against flat TPDF
    {
        const auto flat = dec190zuc::ditherError (DitherKind::tpdf, 16, 44100.0, 1 << 14);
        const auto psycho = dec190zuc::ditherError (DitherKind::psycho, 16, 44100.0, 1 << 14);
        const auto mid = 10.0 * std::log10 (dec190zuc::bandPower (psycho, 44100.0, 2500.0, 4500.0) / dec190zuc::bandPower (flat, 44100.0, 2500.0, 4500.0));
        const auto top = 10.0 * std::log10 (dec190zuc::bandPower (psycho, 44100.0, 18000.0, 21000.0) / dec190zuc::bandPower (flat, 44100.0, 18000.0, 21000.0));
        std::printf ("  psycho vs TPDF: 2.5-4.5 kHz %+.1f dB, 18-21 kHz %+.1f dB\n", mid, top);
        CHECK (mid < -15.0 && top > 15.0);
    }
    // shaped at 16 bit = FL's law (FUN_012c7510): on the grid, FL's 32767 scale (a constant 0.5 averages 0.5·32767/32768),
    // the noise shaped by 1 − z⁻¹ + ½z⁻² on a first-difference TPDF (the lows far under flat TPDF's)
    {
        Dither d (16, DitherKind::shaped, 44100.0);
        std::vector<float> x (1 << 15, 0.5f);
        d.process (x.data(), (int) x.size(), 0);
        double mean = 0.0;
        bool grid = true;
        for (const auto v : x)
        {
            const auto k = ((double) v - (double) d.writerBias()) * 32768.0;
            grid = grid && std::abs (k - std::round (k)) < 1.0e-3;
            mean += k / (double) x.size();
        }
        std::printf ("  FL law: mean code %.3f (FL: 0.5 x 32767 = 16383.5)\n", mean);
        CHECK (grid && std::abs (mean - 16383.5) < 0.05);
        const auto flLaw = dec190zuc::ditherError (DitherKind::shaped, 16, 44100.0, 1 << 14);
        const auto flat = dec190zuc::ditherError (DitherKind::tpdf, 16, 44100.0, 1 << 14);
        const auto low = 10.0 * std::log10 (dec190zuc::bandPower (flLaw, 44100.0, 200.0, 1200.0) / dec190zuc::bandPower (flat, 44100.0, 200.0, 1200.0));
        const auto top = 10.0 * std::log10 (dec190zuc::bandPower (flLaw, 44100.0, 18000.0, 21000.0) / dec190zuc::bandPower (flat, 44100.0, 18000.0, 21000.0));
        std::printf ("  FL law vs TPDF: 0.2-1.2 kHz %+.1f dB, 18-21 kHz %+.1f dB\n", low, top);
        CHECK (low < -8.0 && top > 3.0);
    }
    // psycho at 96 kHz: the 2nd-order shaper (the filter is for 44.1 / 48 kHz)
    {
        Dither a (16, DitherKind::psycho, 96000.0), b (16, true);
        std::vector<float> x (1024), y;
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = (float) (0.1 * std::sin (0.02 * (double) i));
        y = x;
        a.process (x.data(), 1024, 0);
        b.process (y.data(), 1024, 0);
        CHECK (x == y);
    }
}

// --- pan laws (E-panLaws 822115) ---------------------------------------------------------------------------------------

TEST (dec190zuc_pan_laws)
{
    using namespace lynx;
    const auto db = [] (float g) { return 20.0 * std::log10 (std::max (1.0e-9, (double) g)); };
    // the centre against a side panned hard: −3, −4.5, −6 and 0 dB; the near side at 0 dB at its own edge, the far one silent
    const double centre[5] { 0.0, -3.0103, -4.5154, -6.0206, 0.0 };
    for (int law = 1; law <= 4; ++law)
    {
        float l = 0.0f, r = 0.0f;
        panLawGains (law, 0.0f, l, r);
        CHECK (std::abs (db (l) - centre[law]) < 0.01 && l == r);
        panLawGains (law, -1.0f, l, r);
        CHECK (std::abs (l - 1.0f) < 1.0e-6f && r == 0.0f);
        panLawGains (law, 1.0f, l, r);
        CHECK (l == 0.0f && std::abs (r - 1.0f) < 1.0e-6f);
        std::printf ("  law %d: centre %.2f dB\n", law, db (l == 0.0f ? (panLawGains (law, 0.0f, l, r), l) : l));
    }
    // law 0 = FL's matrices, bit for bit (the default and every project before); a dB law has no fold
    MixerTrack t;
    for (const auto pan : { -1.0f, -0.4f, 0.0f, 0.3f, 1.0f })
        for (const auto tri : { false, true })
        {
            const auto a = mixerMatrix (t, 0.7f, pan, tri, 0.0f);
            const auto b = mixerMatrix (t, 0.7f, pan, tri, 0.0f, 0);
            CHECK (a == b);
            const auto c = mixerMatrix (t, 0.7f, pan, tri, 0.0f, 1);
            CHECK (c.rl == 0.0f && c.lr == 0.0f);
        }
    CHECK (mixerMatrix (t, unityFader, 0.0f, false, 0.0f, 3).ll == 0.5f); // (the fast path is FL's only)
    // (.lynx: LYNX --dec190zuctest)
}

// --- crossfade shapes (E-fades 8015a3, LYNX extra) ---------------------------------------------------------------------

TEST (dec190zuc_crossfade_shape_pairs)
{
    using namespace lynx;
    using clipops::CrossfadeShape;
    const auto pair = [] {
        std::vector<Clip> clips (2);
        for (auto& c : clips)
        {
            c.kind = ClipKind::audio;
            c.channel = 0;
            c.track = 2;
            c.length = 8 * ppq;
        }
        clips[1].start = 6 * ppq; // (an overlap of two beats)
        return clips;
    };
    // FL's Create crossfade alone and the S-curve shape on fresh clips: the same clips (a pair nobody shapes keeps its bits)
    {
        auto a = pair(), b = pair();
        CHECK (clipops::createCrossfades (a, 0, 1, {}) == 1);
        CHECK (clipops::createShapedCrossfades (b, 0, 1, {}, CrossfadeShape::sCurve) == 1);
        CHECK (a == b && a[0].fadeOut == 2 * ppq && a[1].fadeIn == 2 * ppq);
    }
    const auto overlap = (double) (2 * ppq);
    for (const auto shape : { CrossfadeShape::sCurve, CrossfadeShape::equalPower, CrossfadeShape::equalGain, CrossfadeShape::fastStart, CrossfadeShape::slowStart })
    {
        auto clips = pair();
        CHECK (clipops::createShapedCrossfades (clips, 1, 0, {}, shape) == 1);
        double worstSum = 0.0, worstPower = 0.0, worstMirror = 0.0, middle = 0.0;
        for (int k = 0; k <= 64; ++k)
        {
            const auto x = overlap * k / 64.0;
            const auto out = (double) clipops::fadePreviewGain (clips[0], 6.0 * ppq + x); // (a's fade out over the overlap)
            const auto in = (double) clipops::fadePreviewGain (clips[1], x);
            const auto inMirror = (double) clipops::fadePreviewGain (clips[1], overlap - x);
            worstSum = std::max (worstSum, std::abs (out + in - 1.0));
            worstPower = std::max (worstPower, std::abs (out * out + in * in - 1.0));
            worstMirror = std::max (worstMirror, std::abs (out - inMirror));
            if (k == 32)
                middle = in;
        }
        std::printf ("  shape %d: |sum - 1| %.4f, |power - 1| %.4f, mirror %.2g, fade-in at the middle %.3f\n", (int) shape, worstSum, worstPower, worstMirror, middle);
        CHECK (worstMirror < 1.0e-5);
        if (shape == CrossfadeShape::equalPower)
            CHECK (worstPower < 1.0e-5 && std::abs (middle - std::sqrt (0.5)) < 1.0e-5);
        if (shape == CrossfadeShape::equalGain || shape == CrossfadeShape::sCurve)
            CHECK (worstSum < 1.0e-5 && std::abs (middle - 0.5) < 1.0e-5);
        if (shape == CrossfadeShape::fastStart)
            CHECK (middle > 0.6);
        if (shape == CrossfadeShape::slowStart)
            CHECK (middle < 0.4);
    }
}

// --- FL's loop crossfade (E-fades 7e7f30): the auto-sampler's Loop panel = Edison's Loop tuner without blur -----------------

TEST (dec190zuc_fl_loop_crossfade_law)
{
    using namespace lynx;
    // the tension warp: T 0 is straight; FL's default T 250 gives 0.703 in the middle (near equal power)
    CHECK (flloop::Warp (0) (0.3f) == 0.3f);
    std::printf ("  W(0.5) at T 250: %.4f, at T 1000: %.4f\n", flloop::Warp (250) (0.5f), flloop::Warp (1000) (0.5f));
    CHECK (std::abs (flloop::Warp (250) (0.5f) - 0.7034f) < 1.0e-3f && std::abs (flloop::Warp (250) (0.0f)) < 1.0e-6f && std::abs (flloop::Warp (250) (1.0f) - 1.0f) < 1.0e-6f);
    // the root period: FL's 440·2^((note − 57)/12)
    CHECK (std::abs (flloop::rootPeriod (48000.0, 57.0) - 48000.0 / 440.0) < 1.0e-9);
    // a second of noise at 48 kHz, loop [0, 47999], defaults (2500 / 250 / 5), root 57: keep = 36000 cut to whole steps of
    // 8 periods (872.73 frames): 41 steps = 35781.8 → 35782 frames, s' = 12218, L = 12218
    std::vector<float> a (48000), b;
    std::uint32_t seed = 12345;
    for (auto& x : a)
    {
        seed = seed * 1664525u + 1013904223u;
        x = (float) ((double) (seed >> 8) / 16777216.0 * 2.0 - 1.0);
    }
    b = a;
    const auto start = flloop::tune ({ &b }, 0, 47999, 48000.0, 57.0, {});
    std::printf ("  new loop start %lld\n", (long long) start);
    CHECK (start == 12218);
    // the law, computed apart: out[e - d + 1] = W(x) in[e - d + 1] + W(1 - x) in[s' - d], x = ½(1 + cos π(1 - d/L))
    const flloop::Warp w (250);
    double worst = 0.0;
    const std::int64_t length = 12218, e = 47999;
    for (std::int64_t d = 1; d < length; ++d)
    {
        const auto x = (float) ((std::cos ((1.0 - (double) d / (double) length) * 3.141592653589793) + 1.0) * 0.5);
        const auto want = a[(std::size_t) (e - d + 1)] * w (x) + a[(std::size_t) (start - d)] * w (1.0f - x);
        worst = std::max (worst, (double) std::abs (want - b[(std::size_t) (e - d + 1)]));
    }
    CHECK (worst == 0.0);
    // untouched: everything before e - L + 2, and the frames before the new start
    bool same = true;
    for (std::int64_t i = 0; i < e - length + 2; ++i)
        same = same && a[(std::size_t) i] == b[(std::size_t) i];
    CHECK (same);
    // snap 1: no snapping (step 1): keep = 36000 exactly, s' = 12000
    auto c = a;
    flloop::Settings noSnap;
    noSnap.snap = 1;
    CHECK (flloop::tune ({ &c }, 0, 47999, 48000.0, 57.0, noSnap) == 12000);
    // T 0 on a constant: the raised-cosine pair sums to 1 (the level holds through the joint)
    std::vector<float> ones (4800, 1.0f);
    flloop::Settings flat;
    flat.tension = 0;
    flat.snap = 1;
    flloop::tune ({ &ones }, 0, 4799, 48000.0, 57.0, flat);
    double dev = 0.0;
    for (const auto v : ones)
        dev = std::max (dev, (double) std::abs (v - 1.0f));
    CHECK (dev < 1.0e-6);
}

TEST (dec190zuc_autosampler_loop_panel)
{
    using namespace lynx;
    autosample::Options o;
    o.lowKey = 57;
    o.highKey = 60;
    o.keysPerZone = 4;
    o.rootOffset = 0;
    o.holdSeconds = 0.5;
    o.maxSeconds = 0.5;
    o.stopOnSilence = false;
    const auto plan = autosample::plan (o, 120.0);
    CHECK (plan.takes.size() == 1 && plan.takes[0].key == 57);
    const double sr = 48000.0;
    const auto frames = (int) (sr * 2.0);
    std::vector<float> l ((std::size_t) frames), r ((std::size_t) frames);
    for (int i = 0; i < frames; ++i)
        l[(std::size_t) i] = r[(std::size_t) i] = (float) (0.5 * std::sin (2.0 * 3.141592653589793 * 440.0 * i / sr));
    // off (FL's default): no loop, the same samples as before
    const auto plain = autosample::cutTakes (l.data(), r.data(), frames, sr, plan, o);
    CHECK (plain.size() == 1 && plain[0].loopEnd == 0 && plain[0].loopStart == 0);
    // on, start at beat 1 (0.5 s at 120 BPM), no crossfade: the loop runs from there to the take's last frame
    auto looped = o;
    looped.loop = true;
    looped.loopUnits = 1;
    looped.loopStart = 1.0;
    const auto a = autosample::cutTakes (l.data(), r.data(), frames, sr, plan, looped);
    CHECK (a.size() == 1 && a[0].left == plain[0].left && a[0].loopStart == 24000 && a[0].loopEnd == (std::int64_t) a[0].left.size() - 1);
    // and with FL's crossfade: the start moves later, the audio changes only inside the crossfade
    looped.loopCrossfade = true;
    const auto b = autosample::cutTakes (l.data(), r.data(), frames, sr, plan, looped);
    CHECK (b.size() == 1 && b[0].loopStart > 24000 && b[0].left != plain[0].left && b[0].left.size() == plain[0].left.size());
    // the zones: continuous loop on the take's frames
    const auto zones = autosample::zones (plan, { "take.wav" }, { { b[0].loopStart, b[0].loopEnd } });
    CHECK (zones.size() == 1 && zones[0].loopMode == 1 && zones[0].loopStart == b[0].loopStart && zones[0].loopEnd == b[0].loopEnd);
    CHECK (autosample::zones (plan, { "take.wav" }, { { 0, 0 } })[0].loopMode == 0);
    std::printf ("  take %zu frames, loop %lld..%lld\n", b[0].left.size(), (long long) b[0].loopStart, (long long) b[0].loopEnd);
}

// Live's Split Stereo Pan (Mixer/PanMode 1): opens in 190zp-B's Split Stereo Pan Mode with the two knobs as they are (integration 7,
// round 191b: 190zu-C imported it as the knobs' middle and their spread; integration 6 already had 190zp-B's exact mode); PanMode 0 as before
TEST (dec190zuc_als_split_stereo_pan)
{
    using namespace lynx;
    const auto set = [] (const std::string& extra) {
        std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
        s += "<AudioTrack Id=\"20\">" + als175a::name ("Bus") + als175a::v ("TrackGroupId", "-1") + "<DeviceChain>" + als175a::mixer (200, 1.0, 0.25, true, {}, extra) +
             "<AudioOutputRouting>" + als175a::v ("Target", "AudioOut/Main") + "</AudioOutputRouting><DeviceChain><Devices /></DeviceChain></DeviceChain></AudioTrack>";
        s += "</Tracks><MainTrack><DeviceChain>" +
             als175a::mixer (900, 1.0, 0.0, true, {}, "<Tempo><Manual Value=\"120\" /></Tempo><TimeSignature><Manual Value=\"201\" /></TimeSignature>") +
             "</DeviceChain></MainTrack><Scenes /></LiveSet>\n</Ableton>\n";
        return s;
    };
    const auto bus = [] (const std::optional<Song>& song) -> const MixerTrack* {
        if (! song)
            return nullptr;
        for (const auto& m : song->mixer)
            if (m.name == "Bus")
                return &m;
        return nullptr;
    };
    const auto knobs = [] (int mode, double l, double r) {
        return "<PanMode Value=\"" + std::to_string (mode) + "\" /><SplitStereoPanL><Manual Value=\"" + std::to_string (l) +
               "\" /></SplitStereoPanL><SplitStereoPanR><Manual Value=\"" + std::to_string (r) + "\" /></SplitStereoPanR>";
    };
    // PanMode 0 (every set seen): the Pan knob, no width change
    const auto plain = als190xe::load (set (knobs (0, -1.0, 1.0)));
    const auto* p = bus (plain);
    CHECK (p != nullptr && std::abs (p->pan - 0.25f) < 1.0e-6f && p->stereo == 0.0f && ! p->swapChannels);
    CHECK (p != nullptr && ! p->splitPan);
    // split -0.2 / 0.6: the two knobs kept, the Pan knob and the width untouched
    const auto split = als190xe::load (set (knobs (1, -0.2, 0.6)));
    const auto* q = bus (split);
    CHECK (q != nullptr && q->splitPan && std::abs (q->panLeft + 0.2f) < 1.0e-6f && std::abs (q->panRight - 0.6f) < 1.0e-6f);
    CHECK (q != nullptr && std::abs (q->pan - 0.25f) < 1.0e-6f && q->stereo == 0.0f && ! q->swapChannels);
    // crossed knobs: kept crossed (the mode's own matrix swaps the sides)
    const auto crossedSong = als190xe::load (set (knobs (1, 1.0, -1.0)));
    const auto* crossed = bus (crossedSong);
    CHECK (crossed != nullptr && crossed->splitPan && crossed->panLeft == 1.0f && crossed->panRight == -1.0f && ! crossed->swapChannels);
}
