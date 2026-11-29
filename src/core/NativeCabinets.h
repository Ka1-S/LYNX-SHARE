#pragma once

// LYNX's own cabinet impulses (round 190sn, QUEUE-0.1.33 item 78 step 6): Hardcore's 20 cabinets and Distructor's
// 55 impulses when FL Studio's files are not on this computer. Nothing of FL's is in them: each impulse is a textbook
// loudspeaker response (RBJ cookbook biquads: the cabinet's low resonance, a mid scoop, the cone's presence peak, a
// notch, a bass and a treble shelf, a 12 kHz low-pass) with floor / wall reflections for the farther microphones. Three
// numbers per impulse come from rendered audio (pink noise through FL's impulse, as the effect convolves it): the level,
// the balance of the lows (125–250 Hz) against 1–2 kHz and the broad tilt from 500 Hz to 8 kHz, which the two shelves
// match (docs/analise/REA_rodada190rh.md §15).
// Revision 1; a changed set gets a new revision.

#include <cstdint>
#include <vector>

namespace lynx::nativecab
{
constexpr int revision = 1;
constexpr int length = 2048; // samples at 44.1 kHz (46 ms)

// Hardcore's cabinet 1…20 as a 44.1 kHz float WAV file (what the effect reads from FL's Imp folder); empty otherwise
const std::vector<std::uint8_t>& hardcoreCabinet (int cabinet);
// Distructor's impulse table entry 1…58 (core/DistructorFx.cpp impulseTable; the four headings are empty): left and
// right (equal for a mono impulse), false for a heading or another number
bool distructorImpulse (int impulse, std::vector<float>& left, std::vector<float>& right);
} // namespace lynx::nativecab
