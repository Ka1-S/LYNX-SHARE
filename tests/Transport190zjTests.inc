// Round 190zj (round 190zf's owner decision D7 b): the rack makes only the transport calls an engine reads
// (Instrument::transportNeeds / transportCalls; core/RackRenderer.cpp renderChannel, a Patcher graph's nodes). Each
// engine's answer is the set of transport overrides it has: an engine without a setSongTempo / setSongPlaying /
// setSongPosition override got the base class's empty function before, so skipping that call changes nothing; the
// engines that read all three take them as one call in the same order. nativebench / sleepcheck output hashes are the
// sound check (every engine, signal and silence).

namespace transport190zj
{
using T = lynx::Instrument;

// what each kind's engine (as makeInstrument builds it) reads; kinds the rack builds elsewhere (plugin, patcher,
// flkeys) fall back to the drum here
inline std::uint8_t expected (lynx::InstrumentKind kind)
{
    using K = lynx::InstrumentKind;
    switch (kind)
    {
        case K::synth: case K::controller: case K::harmless: case K::minisynth: case K::kepler:
        case K::keplerExo: case K::threeosc: case K::beepmap: case K::granulizer: case K::voltage: case K::videoplayer:
        case K::slicex: case K::fpc: case K::pocketSuperSaw: case K::tetra: case K::helix:
            return T::transportPosition;
        case K::sampler: case K::audioClip: case K::fruityslicer:
            return T::transportTempo | T::transportPosition; // (tempo-synced Resample samples, round 190hq)
        case K::drumsynth: case K::gms: case K::poizone: case K::simsynth: case K::sawer: case K::drumaxx: case K::dx10:
            return T::transportAll | T::transportAsOne; // (FL's calls, core/FlCalls.h)
        default:
            return T::transportNone;
    }
}

// records the calls, to check the base class's setTransport
struct Recorder final : lynx::Instrument
{
    std::string calls;
    void prepare (double) noexcept override {}
    void noteOn (int, float) noexcept override {}
    void noteOff (int) noexcept override {}
    void allNotesOff() noexcept override {}
    void render (float*, float*, int, float, float) noexcept override {}
    void setSongTempo (double bpm) noexcept override { calls += "t" + std::to_string ((int) bpm); }
    void setSongPlaying (bool on, int ppq) noexcept override { calls += std::string (on ? "p" : "s") + std::to_string (ppq); }
    void setSongPosition (double ticks) noexcept override { calls += "x" + std::to_string ((int) ticks); }
};
} // namespace transport190zj

TEST (transport190zj_every_engine_names_the_transport_calls_it_reads)
{
    using namespace transport190zj;
    int kinds = 0;
    for (int k = 0; k <= (int) lynx::InstrumentKind::lynxModel; ++k)
    {
        const auto kind = (lynx::InstrumentKind) k;
        auto instrument = lynx::makeInstrument (kind);
        if (instrument == nullptr)
            continue;
        ++kinds;
        const auto needs = instrument->transportNeeds();
        if (needs != expected (kind))
            std::printf ("  kind %d: transportNeeds %d, expected %d\n", k, (int) needs, (int) expected (kind));
        CHECK (needs == expected (kind));
        CHECK (instrument->transportCalls() == needs); // (asked once, then kept)
        CHECK (instrument->transportCalls() == needs);
    }
    CHECK (kinds > 50);
}

TEST (transport190zj_one_call_is_the_three_in_their_order)
{
    using namespace transport190zj;
    Recorder r;
    CHECK (r.transportNeeds() == T::transportAll); // (the default: every call, one by one, as before)
    CHECK (r.transportCalls() == T::transportAll);
    r.setTransport (140.0, true, 96, 480.0);
    CHECK (r.calls == "t140p96x480");
}

// the rack's memo (Instrument::transportRepeats): a new serial always sends; the same one is sent once more (the engine
// sees it twice, or again after a render), then skipped while the channel rests; a render in between sends it again
TEST (transport190zj_stopped_unchanged_transport_is_sent_until_settled_then_skipped)
{
    transport190zj::Recorder r;
    CHECK (! r.transportRepeats (5)); // new serial
    r.restedLastChunk = true;
    CHECK (! r.transportRepeats (5)); // the same, once more: settled
    CHECK (r.transportRepeats (5) && r.transportRepeats (5)); // skipped while resting
    r.restedLastChunk = false; // the channel rendered
    CHECK (! r.transportRepeats (5));
    r.restedLastChunk = true;
    CHECK (r.transportRepeats (5));
    CHECK (! r.transportRepeats (6) && ! r.transportRepeats (6) && r.transportRepeats (6)); // a change: two sends again
}
