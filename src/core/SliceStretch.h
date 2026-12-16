#pragma once

// Round 190zk-C (ledger D-slicing:2.0:b3d12e): FL Studio's two "Special" time-stretch modes, Slice stretch (FL's mode
// value 3) and Slice map (4), as FL renders them offline (REA /mnt/e/lynx-work/dsp035_190zk/c/rea/slicestretch-spec.md,
// FLEngine_x64.dll FUN_00a981f0, unit DSP_Stretching; clean-room: the laws in our own words, no Image-Line code or data).
//  - The slices: the sample's own markers / regions when it has 2 or more, else FL's onset detector (DSP_BeatDetection:
//    two bands of 128-point spectra every 16 samples at 44.1 kHz, peak-held envelopes, a 20 % rise fires, refined to the
//    attack and a zero crossing, 60 ms apart). Audio before the first slice belongs to no slice: silent.
//  - Each slice start moves to trunc (start x ratio); its slot runs to the next slice's new start. Slice stretch
//    stretches the whole slice into its slot (LYNX's stretcher stands in for FL's licensed élastique, a fresh one per
//    slice); Slice map plays it unstretched, cut at the slot's end (plus up to 10 ms) or followed by silence.
//  - Every rendered slice ends with FL's 20 ms declick tail (a high-pass whose corner sweeps to Nyquist, then a 1 ms
//    raised cosine) and is added into a silent buffer (a slice may spill 10 ms into the next). Even at ratio 1.
// A channel plays this only from ChannelDef::engineRev 22 (projects saved before keep LYNX's earlier stand-in).

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "core/Instruments.h"

namespace lynx::slicestretch
{
// FL's onset detector (spec §3): the slice starts (frames, ascending) of `sample`; none for silence
std::vector<std::int64_t> detectOnsets (const SampleData& sample);

// The slice starts the render uses: the sample's markers when it has 2 or more, else detectOnsets
std::vector<std::int64_t> slicesOf (const SampleData& sample);

// FL's declick tail on frames [first, last] of `channel` (spec §2.12): 20 ms ending at the last non-zero sample
void declickTail (float* channel, std::int64_t frames, double sampleRate);

// A whole-slice stretcher: `in` stretched to exactly `frames` frames (Slice stretch). The default is LYNX's
// timeStretch with the general method.
using Stretcher = std::function<std::shared_ptr<SampleData> (const SampleData& in, std::int64_t frames)>;

// The render: `mode` 3 (Slice stretch) or 4 (Slice map), `ratio` = new length / old length. nullptr for another mode
// or an empty sample.
std::shared_ptr<SampleData> render (const SampleData& sample, double ratio, int mode, const Stretcher& stretcher = {});
} // namespace lynx::slicestretch
