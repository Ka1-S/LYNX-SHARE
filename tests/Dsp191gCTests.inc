// --- Round 191g-C (0.1.35 FL captures): Fruity Big Clock's saved state, the Keyboard Controller's smoothing (revision 28)

#include "core/FlExtraFx.h"

TEST (dsp191gc_big_clock_state)
{
    using namespace lynx;
    namespace bc = flextra::bigclock;
    // FL 2026's saves (B-FruityBigClock captures): version 2, upper clock beats / steps, colour 0…4
    const std::vector<std::uint8_t> def { 2, 1, 0, 0, 0, 0 }, steps { 2, 0, 0, 0, 0, 0 }, colour4 { 2, 1, 4, 0, 0, 0 };
    auto s = bc::parseFl (def);
    CHECK (s && s->beats && s->colour == 0);
    s = bc::parseFl (steps);
    CHECK (s && ! s->beats && s->colour == 0);
    s = bc::parseFl (colour4);
    CHECK (s && s->beats && s->colour == 4);
    CHECK (bc::writeFl (*s) == colour4);
    CHECK (bc::parseFl ({}) && bc::parseFl ({})->beats); // a new instance
    CHECK (! bc::parseFl ({ 1, 0, 0 }) && ! bc::parseFl ({ 2, 1 }));
    auto slot = makeEffectSlot (EffectKind::bigClock);
    CHECK (bc::fromFl (steps, slot) && bc::displayOf (slot.params[bc::display]) == bc::Display::barStepTick && slot.state.vec() == steps);
    slot = makeEffectSlot (EffectKind::bigClock);
    CHECK (bc::fromFl (colour4, slot) && bc::displayOf (slot.params[bc::display]) == bc::Display::barBeatTick);
    const auto imported = effectFromFl ("Fruity Big Clock", steps, 120.0);
    CHECK (imported && imported->kind == EffectKind::bigClock && bc::displayOf (imported->params[bc::display]) == bc::Display::barStepTick);
}

namespace dsp191gc
{
// a Keyboard Controller channel at revision `rev`: key 72 = 1.0, released to 0, smoothing (att, rel); the output after
// `blocks` blocks of 64 samples at 44.1 kHz from a note-on at block 0 (and a note-off at block `offAt`)
std::vector<float> keyboardRun (int rev, int att, int rel, int blocks, int offAt)
{
    using namespace lynx;
    auto d = *parseKeyboardController (defaultKeyboardController());
    d.keys.fill (0.0f);
    d.keys[72] = 1.0f;
    d.noteOffValue = 0.0f;
    d.autoRelease = true;
    ChannelDef c;
    c.instrument = InstrumentKind::controller;
    writeKeyboardController (d, c.controllerState);
    std::memcpy (c.controllerState.data() + 4, &att, 4);
    std::memcpy (c.controllerState.data() + 8, &rel, 4);
    c.engineRev = rev;
    auto inst = makeInstrument (InstrumentKind::controller);
    inst->prepare (44100.0);
    inst->configure (c, 120.0);
    std::vector<float> out;
    float l[64] {}, r[64] {};
    out.push_back (inst->controlOutput (0)); // before any note
    for (int b = 0; b < blocks; ++b)
    {
        if (b == 0)
            inst->noteOn (72, 0.8f);
        if (b == offAt)
            inst->noteOff (72);
        inst->render (l, r, 64, 0.0f, 0.0f);
        out.push_back (inst->controlOutput (0));
    }
    return out;
}
} // namespace dsp191gc

TEST (dsp191gc_keyboard_controller_smoothing)
{
    using namespace lynx;
    CHECK (keyboardSmoothingSeconds (0) == 0.0 && std::abs (keyboardSmoothingSeconds (256) - 0.214) < 1e-12);
    CHECK (std::abs (keyboardSmoothingSeconds (128) - 0.0535) < 1e-12 && keyboardSmoothingSeconds (999) == keyboardSmoothingSeconds (256));
    auto d = parseKeyboardController (defaultKeyboardController());
    CHECK (d && d->attack == 0 && d->release == 0);
    // revision 27: the value jumps, whatever the smoothing (as before)
    const auto old = dsp191gc::keyboardRun (27, 256, 256, 400, 200);
    CHECK (old[0] == 0.5f && old[1] == 1.0f && old[200] == 1.0f && old[201] == 0.0f);
    // revision 28: 0 before the first note; S = 0 jumps; S = 256 glides with tau 214 ms (one block = 64 samples)
    const auto now0 = dsp191gc::keyboardRun (28, 0, 0, 400, 200);
    CHECK (now0[0] == 0.0f && now0[1] == 1.0f && now0[201] == 0.0f);
    const auto glide = dsp191gc::keyboardRun (28, 256, 256, 400, 200);
    const auto tau = 0.214 * 44100.0 / 64.0; // blocks
    CHECK (glide[0] == 0.0f && std::abs (glide[1] - (1.0 - std::exp (-1.0 / tau))) < 1e-5);
    CHECK (std::abs (glide[200] - (1.0 - std::exp (-200.0 / tau))) < 1e-4);
    CHECK (glide[201] < glide[200] && glide[201] > 0.5f); // the release glides too
    // attack only: rises smoothly, falls at once
    const auto att = dsp191gc::keyboardRun (28, 256, 0, 400, 200);
    CHECK (att[1] < 0.1f && att[201] == 0.0f);
}

TEST (dsp191gc_flm_module_arp_velocity_pan_at_28)
{
    using namespace lynx;
    namespace t = flm190jv;
    // a 3x Osc "FL Studio Mobile Rack" whose module arpeggiates (direction Up) and pans by velocity (FL's renders of
    // A-3xOsc:6.0: FL plays both on FL's notes); a named chord / range 0 keep no module arp (further from FL with it)
    const auto stateWith = [] (float chord, float range) {
        auto p = flm190fe::threeOsc();
        p[139] = 0.2f;
        p[126] = 0.8f;
        p[145] = chord;
        p[142] = range;
        return flm190fn::rackState (flm182c::rack (flm::kindNormal, { flm190de::moduleWith (39, 2, p) }));
    };
    const auto plain = stateWith (1.0f / 90.0f, 1.0f / 6.0f), chord = stateWith (3.0f / 90.0f, 1.0f / 6.0f),
               range0 = stateWith (1.0f / 90.0f, 0.0f);
    CHECK (flmThreeOscArpConverts (plain, false) && ! flmThreeOscArpConverts (chord, false) && ! flmThreeOscArpConverts (range0, false));
    CHECK (flmThreeOscArpConverts ({}, false) && flmThreeOscArpConverts ({ 1, 2, 3 }, true));
    const auto lead = [] (const t::Bytes& state, int rev) {
        FlpImportReport report;
        auto o = t::options (report);
        o.channelRev = rev;
        const auto s = importFlp (t::project (state), o);
        return s.channels.empty() ? ChannelDef {} : s.channels[0];
    };
    const auto before = lead (plain, 27), now = lead (plain, 28), now27 = lead (plain, 24); // (lead: the default is 28 now, so "before" names 27)
    CHECK (! before.arp.enabled() && before.misc.velocity.pan == 0.0f); // below 28: as before
    CHECK (now27.arp == before.arp && now27.misc.velocity.pan == before.misc.velocity.pan);
    CHECK (now.engineRev == 28 && now.arp.enabled() && now.misc.velocity.pan == 1.0f); // (8 (v − 0.5) kept in −1…1)
    const auto c = lead (chord, 28), r = lead (range0, 28);
    CHECK (! c.arp.enabled() && ! r.arp.enabled() && c.misc.velocity.pan != 0.0f);
}
