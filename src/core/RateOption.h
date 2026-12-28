#pragma once

// Round 192f (Q72 / Q73, owner decision D11): the project switch "Same sound at every sample rate" (Song::
// sameSoundAtEveryRate, off by default, saved with the project). Some built-ins sound different at another sample rate
// because FL Studio's own code counts in samples or at 44.1 kHz: PoiZone's delay (its high-cut filter's pass-band gain
// depends on where the cut-off sits against the rate, so the echoes ring longer at 96 kHz), and others listed with the
// switch in Settings. Off = FL-exact, as before; on = these built-ins sound at every rate as they do at 44.1 kHz (44.1 kHz
// itself stays byte-identical).
// RackState::build stores the song's switch here; the engines read it when they compute their coefficients. One value for
// the process: the app's live engine and its offline renders play the same project.

#include <atomic>

namespace lynx::rateopt
{
inline std::atomic<bool>& sameSound() noexcept
{
    static std::atomic<bool> on { false };
    return on;
}
} // namespace lynx::rateopt
