// Round 190zf (0.1.35 effects and instruments parity part 3, sub-round "banks"): FL generator bank gaps that FL itself
// repeats (ChannelDef::engineRev 20).

#include "core/ModelParams.h"
#include "core/NativeData.h"
#include "core/NativeEngines.h"
#include "core/Toxic.h"

#include <functional>

namespace banks190zf
{
// a Toxic Biohazard state (the engine's default, waves 0 / 1 only: no DLL needed) with the given tag and one modulation
// slot: source `source` on parameter `target` with amount 1.0
std::vector<std::uint8_t> toxicSlotState (const char* tag, int source, int target)
{
    auto s = lynx::toxicDefaultState();
    std::memcpy (s.data() + 8, tag, 4);
    auto put = [&s] (int index, float x) {
        const auto at = lynx::toxicParamOffset (s, index);
        if (at >= 0)
            std::memcpy (s.data() + at, &x, 4);
    };
    put (16, 0.1f);                    // filter resonance (the slot's target below)
    put (300, 1.0f);                   // filter mode: low pass
    put (15, 0.3f);                    // cutoff
    put (316, (float) source);         // slot 1 source
    put (324, (float) (target + 1));   // slot 1 destination (parameter + 1)
    put (332, 1.0f);                   // slot 1 amount: acb(1, -99, 100)·0.01 = 1.0
    return s;
}

std::vector<float> toxicRun (const std::vector<std::uint8_t>& state, int rev, const std::vector<engine190yg::Ev>& notes = {})
{
    using namespace lynx;
    ChannelDef c;
    c.instrument = InstrumentKind::toxic;
    c.pluginState = state;
    c.engineRev = rev;
    auto inst = makeInstrument (c.instrument);
    if (inst == nullptr)
        return {};
    inst->prepare (44100.0);
    inst->configure (c, 120.0);
    static const std::vector<engine190yg::Ev> two { { 0, 48, true }, { 960, 48, false }, { 1440, 60, true }, { 2400, 60, false } };
    return engine190yg::run (*inst, { 256 }, true, notes.empty() ? two : notes);
}

// interleaved output of `kind`'s LYNX own default channel (no FL data: core/NativeData.h) at revision `rev`: two notes in
// 256-sample blocks at 44.1 kHz, after `silence` samples of silence (not returned); `pluck`: one note of 0.1 s instead,
// then 2.9 s; `edit` changes the channel first
std::vector<float> nativeRun (lynx::InstrumentKind kind, int rev, int silence, bool pluck = false,
                              const std::function<void (lynx::ChannelDef&)>& edit = {})
{
    using namespace lynx;
    noflnatives190rh::Installation none ("");
    const natives::FlAccess noFl {};
    auto c = natives::makeChannel (kind, noFl);
    std::vector<float> out;
    if (! c)
        return out;
    c->engineRev = rev;
    if (edit)
        edit (*c);
    auto inst = makeInstrument (kind);
    if (inst == nullptr)
        return out;
    inst->prepare (44100.0);
    inst->configure (*c, 120.0);
    std::vector<float> l (256), r (256);
    const int blocks = (int) ((pluck ? 3.0 : 1.5) * 44100.0 / 256.0);
    for (int left = silence; left > 0; left -= 256)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        inst->render (l.data(), r.data(), std::min (left, 256), 1.0f, 1.0f);
    }
    for (int b = 0; b < blocks; ++b)
    {
        if (b == 0)
            inst->noteOn (48, 0.8f);
        if (b == (pluck ? 17 : blocks / 3))
            inst->noteOff (48);
        if (b == blocks / 2 && ! pluck)
            inst->noteOn (55, 1.0f);
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        inst->render (l.data(), r.data(), 256, 1.0f, 1.0f);
        for (int i = 0; i < 256; ++i)
            out.push_back (l[(std::size_t) i]), out.push_back (r[(std::size_t) i]);
    }
    return out;
}

// Kepler, Kepler Exo and Transistor Bass at revision 20: a new engine first runs 1536 samples of silence (FL's export
// warm-up), so a revision-20 channel plays what a revision-19 one plays after 1536 samples of silence (and not what it
// plays from the start); 18 and 19 are the same
void checkWarmUp (lynx::InstrumentKind kind)
{
    const auto r18 = nativeRun (kind, 18, 0), r19 = nativeRun (kind, 19, 0), r20 = nativeRun (kind, 20, 0);
    const auto r19late = nativeRun (kind, 19, 1536);
    CHECK (! r19.empty() && noflnatives190rh::rms (r19) > 1e-4);
    CHECK (r18 == r19);      // (below 20: as before)
    CHECK (r20 == r19late);  // (the warm-up: 1536 samples of silence)
    CHECK (r20 != r19);
    std::printf ("  %s: rms revision 19 %.5f, 20 %.5f\n", lynx::natives::instrumentEngine (kind)->name, noflnatives190rh::rms (r19),
                 noflnatives190rh::rms (r20));
}
} // namespace banks190zf

// Toxic Biohazard, revision 20: FL's state load renumbers the modulation sources of an old "TBio" state (1, 2 -> +3;
// 3 and up -> +4), so the old "velocity" (1) is aftertouch (4, 0 without a controller) — FL's render of Pads "Anti-Warm"
// (a TBio velocity slot on the resonance) matches only so (score 5 -> 8). A "TBi2" state is not renumbered; below
// revision 20 a TBio state plays as before.
TEST (banks190zf_toxic_renumbers_old_tbio_modulation_sources_from_revision_20)
{
    using namespace banks190zf;
    const auto oldVel19 = toxicRun (toxicSlotState ("oiBT", 1, 16), 19), oldVel20 = toxicRun (toxicSlotState ("oiBT", 1, 16), 20);
    const auto newVel19 = toxicRun (toxicSlotState ("2iBT", 1, 16), 19), newVel20 = toxicRun (toxicSlotState ("2iBT", 1, 16), 20);
    const auto newAt20 = toxicRun (toxicSlotState ("2iBT", 4, 16), 20), none20 = toxicRun (toxicSlotState ("2iBT", 0, 16), 20);
    CHECK (! oldVel19.empty() && noflnatives190rh::rms (oldVel19) > 1e-5);
    CHECK (oldVel19 == newVel19);  // (below 20: the tag changes nothing, as before)
    CHECK (oldVel20 == newAt20);   // (TBio 1 = TBi2 4, aftertouch)
    CHECK (newAt20 == none20);     // (no aftertouch: the slot adds nothing)
    CHECK (newVel20 != none20);    // (a TBi2 state's velocity still opens the resonance at 20)
    // the old numbering's 3 (LFO 2) is MIDI CC 0 (7) at 20: nothing moves either
    CHECK (toxicRun (toxicSlotState ("oiBT", 3, 16), 20) == none20);
    CHECK (toxicRun (toxicSlotState ("oiBT", 3, 16), 19) != none20);
    std::printf ("  rms TBio velocity slot: revision 19 %.5f, revision 20 %.5f\n", noflnatives190rh::rms (oldVel19), noflnatives190rh::rms (oldVel20));
}

// Toxic Biohazard, revision 20: FL's render sets the rate once more after the saved state, so the smoothed values (filter
// cutoff, the operators' frequency shifts) and the output gain start at the state's values instead of gliding there from
// the constructor's defaults during the first notes (Percussion "Bassrdum 3": score 7 -> 10, the factory bank 75 -> 92
// of 100). The engine's own default state (nothing to glide) plays the same at 19 and 20.
TEST (banks190zf_toxic_sets_the_rate_again_after_the_state_from_revision_20)
{
    using namespace banks190zf;
    auto moved = toxicSlotState ("2iBT", 0, 16); // (low pass on, cutoff and resonance away from the defaults, no slot)
    if (const auto at = lynx::toxicParamOffset (moved, 15); at >= 0)
    {
        const float x = 0.05f; // cutoff: low (a long glide from the default)
        std::memcpy (moved.data() + at, &x, 4);
    }
    const auto plain = lynx::toxicDefaultState();
    CHECK (toxicRun (plain, 18) == toxicRun (plain, 19)); // (below 20: as before)
    CHECK (toxicRun (plain, 19) == toxicRun (plain, 20));
    const auto m19 = toxicRun (moved, 19), m20 = toxicRun (moved, 20);
    CHECK (toxicRun (moved, 18) == m19);
    CHECK (m19 != m20);
    // at 20 the first note's opening equals the same note played a second later (nothing glides any more); at 19 it does not
    const std::vector<engine190yg::Ev> early { { 0, 48, true }, { 480, 48, false } }, late { { 1920, 48, true }, { 2400, 48, false } };
    const auto e20 = toxicRun (moved, 20, early), l20 = toxicRun (moved, 20, late), e19 = toxicRun (moved, 19, early);
    const std::size_t shift = 2 * 44100, len = 2 * 4410; // (1920 ticks at 120 bpm = 1 s; the first 0.1 s, interleaved)
    double d20 = 0.0, d19 = 0.0;
    for (std::size_t i = 0; i < len && shift + i < l20.size(); ++i)
        d20 = std::max (d20, (double) std::fabs (e20[i] - l20[shift + i])), d19 = std::max (d19, (double) std::fabs (e19[i] - l20[shift + i]));
    CHECK (d20 < 1e-4);
    CHECK (d19 > 1e-3);
    std::printf ("  first note against a later one: revision 19 %.6f, revision 20 %.6f\n", d19, d20);
}

TEST (banks190zf_kepler_runs_fl_warm_up_from_revision_20) { banks190zf::checkWarmUp (lynx::InstrumentKind::kepler); }
TEST (banks190zf_kepler_exo_runs_fl_warm_up_from_revision_20) { banks190zf::checkWarmUp (lynx::InstrumentKind::keplerExo); }
TEST (banks190zf_transistor_bass_runs_fl_warm_up_from_revision_20) { banks190zf::checkWarmUp (lynx::InstrumentKind::transistorbass); }

// Kepler (Exo) revision 20: the synth stops after a quarter of a second of silence (round 190yu) only once its output is
// quiet too (below −140 dB), not as soon as its voices are: Kepler Exo's delay and reverb ring on, as in FL's renders
// (Afteraction 4 -> 9, Pseudo Supersaw 4 -> 10: their tails were cut to digital silence). Below 20: as before.
TEST (banks190zf_kepler_exo_keeps_its_effect_tails_from_revision_20)
{
    using namespace banks190zf;
    const auto reverb = [] (lynx::ChannelDef& c) {
        CHECK (lynx::modelparams::setRawValue (c, 0x79, 1.0f)); // Reverb on
        lynx::modelparams::setRawValue (c, 0x80, 1.0f);         // decay: long
        lynx::modelparams::setRawValue (c, 0x85, 1.0f);         // wet
    };
    const auto kind = lynx::InstrumentKind::keplerExo;
    const auto r19 = nativeRun (kind, 19, 0, true, reverb), r19late = nativeRun (kind, 19, 1536, true, reverb);
    const auto r20 = nativeRun (kind, 20, 0, true, reverb), r18 = nativeRun (kind, 18, 0, true, reverb);
    const auto lastSound = [] (const std::vector<float>& x) {
        std::size_t last = 0;
        for (std::size_t i = 0; i < x.size(); ++i)
            if (x[i] != 0.0f)
                last = i;
        return last;
    };
    const auto end19 = lastSound (r19), end20 = lastSound (r20);
    CHECK (r18 == r19);                  // (below 20: as before)
    CHECK (end19 > 2 * 4410 && end19 < r19.size() - 2 * 4410); // (revision 19 stops inside the render ...)
    CHECK (end20 > end19 + 2 * 8820);    // (... revision 20 plays the tail on, at least 0.2 s longer)
    CHECK (r19late.size() == r20.size() && std::equal (r20.begin(), r20.begin() + (std::ptrdiff_t) (end19 - 2 * 4410), r19late.begin()));
    std::printf ("  last sound: revision 19 %.3f s, revision 20 %.3f s\n", (double) end19 / 88200.0, (double) end20 / 88200.0);
}

// Kepler Exo revision 20: a state without a stored Saturation HQ value (every factory preset: 151 values) saturates with
// the plain Padé curve, as FL's renders (Enchantron 4 -> 10, ItaloPulser 4 -> 9); a stored value is kept; below 20 the
// engine's default (HQ on) as before
TEST (banks190zf_kepler_exo_saturation_hq_off_when_not_stored_from_revision_20)
{
    using namespace banks190zf;
    const auto kind = lynx::InstrumentKind::keplerExo;
    // the bare "Kepler-2" stream of LYNX's own default (155 values), saturation on at 0.6, HQ stored as `hq` (< 0: the
    // stream cut to the factory presets' 151 values, version 2)
    const auto sat = [] (float hq) {
        return [hq] (lynx::ChannelDef& c) {
            auto& st = c.pluginState;
            const auto name = std::search (st.begin(), st.end(), std::begin ("Kepler-2"), std::end ("Kepler-2") - 1);
            CHECK (name != st.end() && name - st.begin() >= 16);
            if (name == st.end())
                return;
            std::vector<std::uint8_t> s (name - 16, st.end());
            std::uint32_t n = 0;
            std::memcpy (&n, s.data() + 0x1D, 4);
            CHECK (n == 0x9b);
            const auto put = [&s] (int i, float x) { std::memcpy (s.data() + 0x21 + 4 * i, &x, 4); };
            put (0x86, 1.0f);
            put (0x87, 0.6f);
            if (hq >= 0.0f)
                put (0x98, hq);
            else
            {
                const std::uint32_t version = 2, cut = 151; // (version 2 reads no bytes after the matrix)
                s.erase (s.begin() + 0x21 + 4 * cut, s.begin() + 0x21 + 4 * 0x9b);
                std::memcpy (s.data() + 0x19, &version, 4);
                std::memcpy (s.data() + 0x1D, &cut, 4);
            }
            st = s;
        };
    };
    const auto a20 = nativeRun (kind, 20, 0, false, sat (-1.0f)), off20 = nativeRun (kind, 20, 0, false, sat (0.0f));
    const auto on20 = nativeRun (kind, 20, 0, false, sat (1.0f));
    const auto a19 = nativeRun (kind, 19, 0, false, sat (-1.0f)), on19 = nativeRun (kind, 19, 0, false, sat (1.0f));
    CHECK (! a20.empty() && noflnatives190rh::rms (a20) > 1e-4);
    CHECK (a20 == off20); // (not stored: HQ off)
    CHECK (a20 != on20);  // (stored on: kept)
    CHECK (a19 == on19);  // (below 20: the engine's default, HQ on)
    std::printf ("  rms HQ off %.5f, on %.5f\n", noflnatives190rh::rms (off20), noflnatives190rh::rms (on20));
}

// Kepler, Kepler Exo and Transistor Bass work out the channel's MIDI volume and pan only when the render gains change
// (round 190zf, every revision: the same values without an arctangent and two logarithms per block). A change of the
// gains between blocks still reaches the plugin: a lower volume makes the rest quieter, a pan moves Kepler's sound to one
// side.
TEST (banks190zf_gain_changes_still_reach_kepler_and_transistor_bass)
{
    using namespace lynx;
    for (const auto kind : { InstrumentKind::kepler, InstrumentKind::keplerExo, InstrumentKind::transistorbass })
    {
        const auto run = [kind] (float gl2, float gr2) {
            noflnatives190rh::Installation none ("");
            const natives::FlAccess noFl {};
            auto c = natives::makeChannel (kind, noFl);
            std::vector<float> l (256), r (256);
            double sl = 0.0, sr = 0.0;
            if (! c)
                return std::pair<double, double> {};
            auto inst = makeInstrument (kind);
            inst->prepare (44100.0);
            inst->configure (*c, 120.0);
            inst->noteOn (48, 0.8f);
            for (int b = 0; b < 160; ++b)
            {
                std::fill (l.begin(), l.end(), 0.0f);
                std::fill (r.begin(), r.end(), 0.0f);
                const bool late = b >= 80;
                inst->render (l.data(), r.data(), 256, late ? gl2 : 1.0f, late ? gr2 : 1.0f);
                if (b >= 120)
                    for (int i = 0; i < 256; ++i)
                        sl += (double) l[(std::size_t) i] * l[(std::size_t) i], sr += (double) r[(std::size_t) i] * r[(std::size_t) i];
            }
            return std::pair<double, double> { sl, sr };
        };
        const auto same = run (1.0f, 1.0f), quieter = run (0.3f, 0.3f), left = run (1.0f, 0.2f);
        CHECK (same.first > 0.0 && same.second > 0.0);
        CHECK (quieter.first < 0.5 * same.first && quieter.second < 0.5 * same.second);
        if (kind != InstrumentKind::transistorbass) // (Transistor Bass takes the pan at a note's start only, as before)
            CHECK (left.second < 0.5 * left.first);
        std::printf ("  %s: level after the change %.3f of before, pan L/R %.3f\n", natives::instrumentEngine (kind)->name,
                     quieter.first / same.first, left.second / std::max (left.first, 1e-30));
    }
}
