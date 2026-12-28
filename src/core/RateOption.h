#pragma once

// Round 192f (Q72 / Q73, owner decision D11): the project switch "Same sound at every sample rate" (Song::
// sameSoundAtEveryRate, off by default, saved with the project). Some built-ins sound different at another sample rate
// because FL Studio's own code counts in samples or at 44.1 kHz: PoiZone's delay (its high-cut filter's pass-band gain
// depends on where the cut-off sits against the rate, so the echoes ring longer at 96 kHz), Toxic Biohazard's envelope
// clock, MiniSynth's envelopes and low cut, FL Slayer's amp low cut. Off = FL-exact, as before; on = these built-ins come
// much closer to their 44.1 kHz sound at other rates (44.1 kHz itself stays byte-identical).
// Per project (192d's reading: two windows, two projects): the switch is the RackState's (built from its song), and the
// renderer sets it for the thread that runs the rack's engines (rateopt::Scope at each entry of RackRenderer that renders,
// on the caller's thread and on its worker threads). The engines read sameSound() while they render. Anything that renders
// outside a RackRenderer (tools, previews) reads off: FL's sound.

namespace lynx::rateopt
{
inline bool& current() noexcept
{
    thread_local bool on = false;
    return on;
}

inline bool sameSound() noexcept { return current(); }

// sets the switch for this thread while the scope lasts (nested scopes restore the outer value)
struct Scope
{
    bool before;
    explicit Scope (bool on) noexcept : before (current()) { current() = on; }
    ~Scope() { current() = before; }
    Scope (const Scope&) = delete;
    Scope& operator= (const Scope&) = delete;
};
} // namespace lynx::rateopt
