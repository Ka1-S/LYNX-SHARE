// Round 190sn (QUEUE-0.1.33 item 78, step 6): FL's natives without FL Studio, the rest — LYNX's own cabinet impulses
// (Hardcore, Distructor), FL Keys' electric piano and organ, the starting states of Maximus / Vocodex, and the state
// presets of Maximus and Distructor.

#include "core/DistructorFx.h"
#include "core/EffectPresets.h"
#include "core/FlKeys.h"
#include "core/HardcoreFx.h"
#include "core/HarmlessFx.h"
#include "core/MaximusFx.h"
#include "core/NativeCabinets.h"
#include "core/NativeKeys.h"
#include "core/NativeSlots.h"

namespace nofl190sn
{
// a guitar-ish programme: decaying square chords, stereo interleaved at 44.1 kHz
std::vector<float> programme (double seconds = 1.5)
{
    std::vector<float> x;
    const auto n = (int) (seconds * 44100.0);
    for (int i = 0; i < n; ++i)
    {
        const auto t = i / 44100.0, local = std::fmod (t, 0.5);
        double v = 0.0;
        for (const double f : { 82.4, 123.5, 164.8 })
            v += (std::fmod (t * f, 1.0) < 0.5 ? 0.15 : -0.15) * std::exp (-local * 4.0);
        x.push_back ((float) v), x.push_back ((float) v);
    }
    return x;
}
double rms (const std::vector<float>& x)
{
    double s = 0.0;
    for (const auto v : x)
        s += (double) v * v;
    return x.empty() ? 0.0 : std::sqrt (s / (double) x.size());
}
bool finite (const std::vector<float>& x)
{
    return std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); });
}
std::vector<float> throughEffect (const lynx::EffectSlot& slot, std::vector<float> x)
{
    auto fx = lynx::makeEffect (slot);
    if (fx == nullptr)
        return {};
    fx->prepare (44100.0);
    fx->reset();
    const auto frames = (int) (x.size() / 2);
    std::vector<float> l (512), r (512);
    for (int at = 0; at < frames; at += 512)
    {
        const auto n = std::min (512, frames - at);
        for (int i = 0; i < n; ++i)
            l[(std::size_t) i] = x[2 * (std::size_t) (at + i)], r[(std::size_t) i] = x[2 * (std::size_t) (at + i) + 1];
        fx->process (l.data(), r.data(), n, slot.params, 120.0);
        for (int i = 0; i < n; ++i)
            x[2 * (std::size_t) (at + i)] = l[(std::size_t) i], x[2 * (std::size_t) (at + i) + 1] = r[(std::size_t) i];
    }
    return x;
}
} // namespace nofl190sn

TEST (nofl190sn_cabinets)
{
    using namespace lynx;
    // Hardcore's 20: float WAVs of 2048 frames the effect reads, all different, deterministic, finite, not silent
    std::set<std::vector<std::uint8_t>> seen;
    for (int c = 1; c <= 20; ++c)
    {
        const auto& wav = nativecab::hardcoreCabinet (c);
        CHECK (wav.size() >= 44 + 2048 * 4 && std::memcmp (wav.data(), "RIFF", 4) == 0);
        CHECK (seen.insert (wav).second);
        CHECK (&wav == &nativecab::hardcoreCabinet (c));
    }
    CHECK (nativecab::hardcoreCabinet (0).empty() && nativecab::hardcoreCabinet (21).empty());
    // Distructor's 55 (the four headings have none)
    int count = 0;
    for (int i = 0; i <= 58; ++i)
    {
        std::vector<float> l, r;
        const auto has = nativecab::distructorImpulse (i, l, r);
        CHECK (has == ! (i == 0 || i == 20 || i == 27 || i == 38));
        if (! has)
            continue;
        ++count;
        CHECK (l.size() == (std::size_t) nativecab::length && r.size() == l.size() && nofl190sn::finite (l) && nofl190sn::rms (l) > 1e-4);
    }
    CHECK (count == 55);
    // a new Hardcore without FL's impulses: the Cabinet changes the sound (it bypassed the cabinet before)
    auto slot = makeEffectSlot (EffectKind::hardcore);
    const auto dry = nofl190sn::throughEffect (slot, nofl190sn::programme());
    slot.params[(std::size_t) hardcore::pCabinet] = hardcore::toSlot (hardcore::pCabinet, 3.0f);
    const auto cab = nofl190sn::throughEffect (slot, nofl190sn::programme());
    CHECK (nofl190sn::finite (cab) && cab.size() == dry.size() && cab != dry);
    // FL's impulse in the slot still wins
    if (! realFlpDir.empty())
    {
        const auto file = std::filesystem::path (realFlpDir).parent_path() / "Plugins/Fruity/Effects/Hardcore/Imp/Model C.wav";
        std::ifstream f (file, std::ios::binary);
        std::vector<std::uint8_t> bytes { std::istreambuf_iterator<char> (f), {} };
        if (! bytes.empty())
        {
            auto fl = slot;
            fl.state = hardcore::packCabinets ({ { 3, bytes } });
            const auto withFl = nofl190sn::throughEffect (fl, nofl190sn::programme());
            CHECK (withFl != cab);
        }
    }
}

TEST (nofl190sn_maximus_designs)
{
    using namespace lynx;
    // the curve: identity below the knee, the ratio above it, never over the ceiling
    nativeslots::MaximusDesign d;
    d.band[3].law = nativeslots::Law { -12.0, 4.0, 0.0, 0.0, -1.0 };
    const auto pts = maximusfx::curvePoints (maximusfx::pack ({ hlfx::MaximusBuild::shared, -1, nativeslots::maximusState (d) }), 3);
    CHECK (pts.size() == 33);
    for (const auto& [x, y] : pts)
        CHECK (y <= x + 1e-6f && y <= 0.4775f);
    CHECK (hlfx::makeMaximusPreset (nativeslots::maximusState (nativeslots::defaultMaximus())) != nullptr);
}

TEST (nofl190sn_flkeys)
{
    using namespace lynx;
    for (const std::string name : { "Rhodes", "Grand Piano", "Roto Organ" })
    {
        CHECK (nativekeys::hasOwn (name));
        flkeys::FlKeysTable t;
        std::vector<flkeys::FileSamples> files;
        CHECK (nativekeys::build (name, t, files) && files.size() == t.files.size());
        const auto wt = flkeys::buildWavetable (t, files);
        CHECK (wt != nullptr);
        if (wt == nullptr)
            continue;
        flkeys::State st;
        st.wavetable = name;
        st.knobs = { 0, 0, 0, 0, 500, 1000, 0, 1000, 0, 0, 0, 0, 0, 20000, 0 };
        std::vector<flkeys::RefNote> notes;
        for (int k = 0; k < 6; ++k)
        {
            flkeys::RefNote n;
            n.start = k * 22050, n.key = 30 + 12 * k, n.initVol = n.finalVol = 0.3 + 0.12 * k, n.release = n.start + 15000;
            notes.push_back (n);
        }
        const auto y = flkeys::renderReference (*wt, st, notes, 44100.0, 6 * 22050 + 44100);
        std::vector<float> f (y.begin(), y.end());
        CHECK (nofl190sn::finite (f) && nofl190sn::rms (f) > 0.005);
        CHECK (*std::max_element (f.begin(), f.end()) < 1.5f);
    }
    CHECK (! nativekeys::hasOwn ("mda Piano"));
    // "Rhodes" is the mda ePiano's data as published: with FL installed, the same samples as FL's own Rhodes.dat
    if (! realFlpDir.empty())
    {
        std::ifstream f (std::filesystem::path (realFlpDir).parent_path() / "Plugins/Fruity/Generators/FL Keys/Wavtables/Rhodes.dat", std::ios::binary);
        std::vector<char> b { std::istreambuf_iterator<char> (f), {} };
        flkeys::FlKeysTable t;
        std::vector<flkeys::FileSamples> files;
        if (b.size() > 2 && nativekeys::build ("Rhodes", t, files))
        {
            const auto n = std::min (files[0].samples.size(), b.size() / 2);
            CHECK (n > 422000 && std::memcmp (files[0].samples.data(), b.data(), n * 2) == 0);
        }
    }
    // the bank: FL Keys is available without FL; every preset is LYNX's set
    CHECK (banks::hasBank (InstrumentKind::flkeys) && banks::bankOf (InstrumentKind::flkeys).size() == 14);
    for (std::size_t i = 0; i < banks::bankOf (InstrumentKind::flkeys).size(); ++i)
    {
        ChannelDef c;
        c.instrument = InstrumentKind::flkeys;
        banks::bankOf (InstrumentKind::flkeys)[i].apply (c);
        const auto st = flkeys::parseState (c.pluginState);
        CHECK (st && nativekeys::hasOwn (st->wavetable) && c.samplePath == "lynxdata:flkeys/1");
    }
    CHECK (natives::available (*natives::instrumentEngine (InstrumentKind::flkeys), natives::FlAccess {}));
}

TEST (nofl190sn_effect_starts_and_presets)
{
    using namespace lynx;
    // Maximus' own start: no compression (as FL's Default preset), a 0 dBFS ceiling on the master
    if (const auto slot = nativeslots::make (EffectKind::maximus))
    {
        const auto quiet = nofl190sn::programme();
        const auto same = nofl190sn::throughEffect (*slot, quiet);
        // (Maximus' band split and lookahead change the waveform, not the level; FL's own Default preset renders the same:
        // docs/analise/REA_rodada190rh.md §18)
        const auto ratioDb = 20.0 * std::log10 (nofl190sn::rms (same) / nofl190sn::rms (quiet));
        if (std::fabs (ratioDb) >= 0.5)
            std::printf ("  Maximus start: %.2f dB\n", ratioDb);
        CHECK (same.size() == quiet.size() && std::fabs (ratioDb) < 0.5);
        auto loud = quiet;
        for (auto& v : loud)
            v *= 4.0f;
        const auto out = nofl190sn::throughEffect (*slot, loud);
        CHECK (nofl190sn::finite (out) && out != loud);
    }
    else
        CHECK (false);
    // Vocodex: a contour source, so "To mod" and "To noise" have something to act on
    if (const auto slot = nativeslots::make (EffectKind::vocodex))
    {
        const auto st = vocodex::parseState (slot->state);
        CHECK (st && st->fromConsonants && ! st->toMod && ! st->toNoise);
    }
    // the state presets: every one renders, finite, not silent
    for (const auto kind : { EffectKind::maximus, EffectKind::distructor })
    {
        const auto& list = presets::factory (kind);
        CHECK (list.size() >= 6);
        for (const auto& p : list)
        {
            auto slot = makeEffectSlot (kind);
            std::vector<std::string> unresolved;
            slot.params = presets::apply (kind, p, 120.0, &unresolved);
            slot.state = p.state;
            CHECK (unresolved.empty() && ! p.state.empty());
            const auto out = nofl190sn::throughEffect (slot, nofl190sn::programme (1.0));
            CHECK (nofl190sn::finite (out) && nofl190sn::rms (out) > 1e-3);
        }
    }
}
