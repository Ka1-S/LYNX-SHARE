#pragma once

// FL Studio's own saved state (plugin record 0xD5) written from a LYNX slot's parameters (round 184a S8a, for the Master
// looks): the inverse of the readers that import these plugins as LYNX's exact engines (FlEffects.cpp). A slot LYNX
// makes has no FL state of its own (FlOrigin), so without these the FL export renders it into the insert instead of
// writing the plugin. Each writer gives the bytes FL itself saves for those control values; the readers' layouts are
// documented in docs/analise/REA_rodada48 (Limiter), REA_rodada51 (Soft Clipper), REA_rodada54 (Stereo Enhancer) and
// REA_rodada56 §2.2 (Multiband Compressor).
// Header only, no JUCE.

#include <cmath>
#include <cstdint>
#include <vector>

#include <optional>
#include <string>

#include "core/ChorusFx.h"
#include "core/EmphasisFx.h"
#include "core/EmphasizerFx.h"
#include "core/FlLegacyFx.h"
#include "core/FlangusFastDist.h"
#include "core/FreqShifterFl.h"
#include "core/FruityBasicFx.h"
#include "core/FruityDelay.h"
#include "core/FruityDynamics.h"
#include "core/FruityFilters.h"
#include "core/FruityMultiband.h"
#include "core/FruityPhaser.h"
#include "core/FruityShapers.h"
#include "core/LowLifterFl.h"
#include "core/LuxeVerb.h"
#include "core/ParametricEqFl.h"
#include "core/PitchShifterFl.h"
#include "core/Reeverb2.h"
#include "core/StereoFx.h"
#include "core/Song.h"
#include "core/VintagePhaser.h"

namespace lynx::flstate
{
inline void putI32 (std::vector<std::uint8_t>& d, std::size_t at, int v)
{
    if (d.size() < at + 4)
        d.resize (at + 4);
    for (int b = 0; b < 4; ++b)
        d[at + (std::size_t) b] = (std::uint8_t) (((std::uint32_t) v >> (8 * b)) & 0xFF);
}

// FL's raw control from LYNX's normalised value over [min, max].
inline int rawOf (float v, int min, int max) noexcept
{
    const auto c = v < 0.0f ? 0.0 : v > 1.0f ? 1.0 : (double) v;
    return min + (int) std::lround (c * (double) (max - min));
}

// Fruity Soft Clipper: two i32 (threshold 1…127, post 0…160), no version word.
inline std::vector<std::uint8_t> softClipper (const EffectParams& p)
{
    const auto s = flshape::softClipperFromParams (p.data());
    std::vector<std::uint8_t> d;
    putI32 (d, 0, s.threshold);
    putI32 (d, 4, s.post);
    return d;
}

// Fruity Balance: two i32 (pan -128…128, volume 0…320, 256 = unity), no version word: the state FL 2026 itself plays
// (tests/FlQ170iTests.inc, wrappedFruityState). Round 190y1 (#315): the Balance "Create pre-FX volume automation" adds.
inline std::vector<std::uint8_t> balance (const EffectParams& p)
{
    const auto s = flbasic::balanceFromParams (p.data());
    std::vector<std::uint8_t> d;
    putI32 (d, 0, s.pan);
    putI32 (d, 4, s.vol);
    return d;
}

// Fruity Stereo Enhancer: six i32 in FL's order (pan, volume, separation, phase offset, effects order, inversion).
inline std::vector<std::uint8_t> stereoEnhancer (const EffectParams& p)
{
    const auto s = stereofx::stereoEnhancerFromParams (p.data());
    std::vector<std::uint8_t> d;
    int at = 0;
    for (int v : { s.pan, s.volume, s.separation, s.delay, s.post, s.invert })
        putI32 (d, (std::size_t) (4 * at++), v);
    return d;
}

// Fruity Limiter: a fresh FL instance's state (version 7, `base`) with the 18 controls at 0x04, side input 0 at 0xA4 and
// the "ceiling exactly" option in bit 0 of byte 0xA8. `base` = FlpExport's fruityLimiterDefaultState().
inline std::vector<std::uint8_t> limiter (const EffectParams& p, std::vector<std::uint8_t> base)
{
    if (base.size() < 0xA9)
        base.resize (0xA9, 0);
    for (int i = 0; i < fldyn::limiterControls; ++i)
        putI32 (base, 4 + 4 * (std::size_t) i, rawOf (p[(std::size_t) i], fldyn::limiterMin[(std::size_t) i], fldyn::limiterMax[(std::size_t) i]));
    putI32 (base, 0xA4, 0);
    base[0xA8] = (std::uint8_t) ((base[0xA8] & ~1u) | (p[(std::size_t) fldyn::limiterControls] >= 0.5f ? 1u : 0u));
    return base;
}

// Fruity Multiband Compressor: version 0 and 30 words (124 bytes, what every FL state in the installation is): the 28
// controls, then the two editor-only words (meter / analyser flags; they never reach the engine), left at 0.
inline std::vector<std::uint8_t> multiband (const EffectParams& p)
{
    std::vector<std::uint8_t> d;
    putI32 (d, 0, 0);
    for (int i = 0; i < flmb::controls; ++i)
        putI32 (d, 4 + 4 * (std::size_t) i, rawOf (p[(std::size_t) i], flmb::controlMin[(std::size_t) i], flmb::controlMax[(std::size_t) i]));
    putI32 (d, 4 + 4 * (std::size_t) flmb::controls, 0);
    putI32 (d, 8 + 4 * (std::size_t) flmb::controls, 0);
    return d;
}

// Fruity Parametric EQ 2 (a slot in FL's law, peqfl): a fresh FL instance's state (version 8, 354 bytes, `base` =
// FlpExport's parametricEq2DefaultState()) with the 36 controls at 0x04, HQ / design in the word at 0x124, the linear
// phase and external-HQ bits of the options byte 0x13D, FFT quality (0x135), cross-fade (0x139) and the band mask
// (0x13E). The A/B copy (0x94) and the display settings stay as a new instance has them. Layout: REA_rodada50 §1.
inline std::vector<std::uint8_t> parametricEq2 (const EffectParams& p, std::vector<std::uint8_t> base)
{
    if (base.size() < 0x142)
        base.resize (0x142, 0);
    const auto s = peqfl::fromParams (p);
    for (int b = 0; b < 7; ++b)
    {
        const auto ub = (std::size_t) b;
        putI32 (base, 4 + 4 * ub, s.gain[ub]);
        putI32 (base, 4 + 4 * (7 + ub), s.freq[ub]);
        putI32 (base, 4 + 4 * (14 + ub), s.width[ub]);
        putI32 (base, 4 + 4 * (21 + ub), s.type[ub]);
        putI32 (base, 4 + 4 * (28 + ub), s.order[ub]);
    }
    putI32 (base, 4 + 4 * 35, s.main);
    using P = peqfl::Processing;
    const bool hq = s.processing != P::plain;
    putI32 (base, 0x124, (hq ? 1 : 0) | (s.processing == P::hqAlternative ? 2 : 0));
    putI32 (base, 0x135, s.linearQuality);
    putI32 (base, 0x139, s.linearFade);
    base[0x13D] = (std::uint8_t) ((base[0x13D] & ~3u) | (s.linearPhase ? 1u : 0u) | (s.processing == P::hqExternal ? 2u : 0u));
    const auto mask = (std::uint32_t) base[0x13E] | ((std::uint32_t) base[0x13F] << 8) | ((std::uint32_t) base[0x140] << 16) | ((std::uint32_t) base[0x141] << 24);
    putI32 (base, 0x13E, (int) ((mask & ~0x7Fu) | (s.mask & 0x7Fu)));
    return base;
}

// ---- round 190y5: every FL-native effect LYNX runs as FL's exact engine, written as FL's own plugin --------------------
// Before, only the Master looks' slots and a LYNX-made Fruity Balance had a writer; every other FL native LYNX made (or an
// imported one edited since) was rendered into its insert and its automation clips were dropped. Each writer below is
// the inverse of the import's reader (FlEffects.cpp → the module's parse / toParams) and writes the layout FL 2026 saves
// for the plugin: its version word, its size and, for the bytes no reader reads (editor-only options), the value every
// FL 2026 state of the installation has [DATA: the Data folder's presets and demo projects, round 190y5
// tools/flstates.py]. Verified by FL 2026 opening and rendering the exports (round 190y5 HANDOFF).

struct Native
{
    std::string plugin;
    std::vector<std::uint8_t> state;
};

// little-endian i32 words at `at` (no version word: `at` = 0)
inline void putWords (std::vector<std::uint8_t>& d, std::size_t at, const int* v, int n)
{
    for (int i = 0; i < n; ++i)
        putI32 (d, at + 4 * (std::size_t) i, v[i]);
}
template <std::size_t N>
inline void putWords (std::vector<std::uint8_t>& d, std::size_t at, const std::array<int, N>& v)
{
    putWords (d, at, v.data(), (int) N);
}

// version word + controls + FL's constant tail
inline std::vector<std::uint8_t> versioned (int version, const int* v, int n, std::initializer_list<std::uint8_t> tail = {})
{
    std::vector<std::uint8_t> d;
    putI32 (d, 0, version);
    putWords (d, 4, v, n);
    d.insert (d.end(), tail.begin(), tail.end());
    return d;
}
inline std::vector<std::uint8_t> bare (const int* v, int n)
{
    std::vector<std::uint8_t> d;
    putWords (d, 0, v, n);
    return d;
}

// FL's raw control over [lo, hi] for each normalised parameter
template <std::size_t N>
inline std::array<int, N> raws (const EffectParams& p, const std::array<int, N>& lo, const std::array<int, N>& hi)
{
    std::array<int, N> r {};
    for (std::size_t i = 0; i < N; ++i)
        r[i] = rawOf (p[i], lo[i], hi[i]);
    return r;
}

inline std::vector<std::uint8_t> panOMatic (const EffectParams& p)
{
    const auto s = flbasic::panOMaticFromParams (p.data());
    const int v[6] { s.pan, s.vol, s.shape, s.target, s.amount, s.speed };
    return bare (v, 6); // six i32, no version (FL 2026: 24 bytes)
}

inline std::vector<std::uint8_t> send (const EffectParams& p)
{
    const auto s = flbasic::sendFromParams (p.data());
    const int v[4] { s.pan, s.vol, s.dry, s.track };
    return bare (v, 4); // pan, volume, dry, the insert (FL 2026: 16 bytes)
}

inline std::vector<std::uint8_t> bloodOverdrive (const EffectParams& p)
{
    const auto s = flbasic::bloodOverdriveFromParams (p.data());
    // version 3, the six controls, the editor-only word and a zero word (every FL state: 36 bytes, the last 8 zero)
    return versioned (3, s.raw.data(), 6, { 0, 0, 0, 0, 0, 0, 0, 0 });
}

inline std::vector<std::uint8_t> fastLP (const EffectParams& p)
{
    const auto s = flfilter::fastLPFromParams (p.data());
    const int v[2] { s.cutoff, s.reso };
    return versioned (1, v, 2);
}

inline std::vector<std::uint8_t> freeFilter (const EffectParams& p)
{
    const auto s = flfilter::freeFilterFromParams (p.data());
    const int v[4] { s.type, s.freq, s.q, s.gain };
    return versioned (2, v, 4, { (std::uint8_t) (s.center ? 1 : 0) });
}

inline std::vector<std::uint8_t> filter (const EffectParams& p)
{
    const auto s = flfilter::filterFromParams (p.data());
    return versioned (2, s.raw.data(), 6, { (std::uint8_t) (s.center ? 1 : 0) });
}

inline std::vector<std::uint8_t> phaseInverter (const EffectParams& p)
{
    const int v[1] { fllegacy::phaseInverterFromParams (p.data()).invert };
    return versioned (1, v, 1);
}
inline std::vector<std::uint8_t> center (const EffectParams& p)
{
    const int v[1] { fllegacy::centerFromParams (p.data()).on };
    return versioned (1, v, 1);
}
inline std::vector<std::uint8_t> bassBoost (const EffectParams& p)
{
    const auto s = fllegacy::bassBoostFromParams (p.data());
    const int v[2] { s.freq, s.amount };
    return versioned (1, v, 2);
}
inline std::vector<std::uint8_t> eq7 (const EffectParams& p)
{
    const auto s = fllegacy::eq7FromParams (p.data());
    return versioned (1, s.gain.data(), fllegacy::eq7Bands);
}
inline std::vector<std::uint8_t> delay1 (const EffectParams& p)
{
    const auto s = fllegacy::delay1FromParams (p.data());
    return versioned (1, s.raw.data(), fllegacy::delay1Params);
}

// Fruity Compressor: version 3, its six controls, the flags word (bit 0 = look-ahead) and the side input (0 here: the
// export's fixSideInputs writes the slot's own)
inline std::vector<std::uint8_t> compressor (const EffectParams& p)
{
    const auto r = raws (p, fldyn::compressorMin, fldyn::compressorMax);
    std::vector<std::uint8_t> d = versioned (3, r.data(), fldyn::compressorControls);
    putI32 (d, 28, p[(std::size_t) fldyn::compressorControls] >= 0.5f ? 1 : 0);
    putI32 (d, 32, 0);
    return d;
}

inline std::vector<std::uint8_t> delay2 (const EffectParams& p)
{
    const auto r = raws (p, fldelay::delay2Min, fldelay::delay2Max);
    return bare (r.data(), fldelay::delay2Controls); // eight i32, no version (FL 2026: 32 bytes)
}
inline std::vector<std::uint8_t> delay3 (const EffectParams& p)
{
    const auto r = raws (p, fldelay::delay3Min, fldelay::delay3Max);
    return versioned (1, r.data(), fldelay::delay3Controls);
}

inline std::vector<std::uint8_t> stereoShaper (const EffectParams& p)
{
    const auto s = stereofx::stereoShaperFromParams (p.data());
    const int v[8] { s.rightToLeft, s.left, s.right, s.leftToRight, s.delay, s.phase, s.send, s.post };
    return versioned (0, v, 8);
}
inline std::vector<std::uint8_t> transientProcessor (const EffectParams& p)
{
    const auto s = stereofx::transientProcessorFromParams (p.data());
    const int v[9] { s.attack, s.drive, s.release, s.gain, s.attackShape, s.releaseShape, s.split, s.balance, s.on };
    return versioned (1, v, 9, { 5, 0, 0, 0, 0, 0x32, 0, 0, 0 }); // (the meters' options: every FL state has them so)
}
inline std::vector<std::uint8_t> spreader (const EffectParams& p)
{
    const auto s = stereofx::spreaderFromParams (p.data());
    const int v[5] { s.width, s.separation, s.lowBypass, s.monoBass, s.enable };
    return versioned (0x10003, v, 5, { 0, 0, 0, 0, 1, 1 });
}

inline std::vector<std::uint8_t> fastDist (const EffectParams& p)
{
    const auto s = fastdistfx::fromParams (p.data());
    const int v[5] { s.pre, s.threshold, s.type, s.mix, s.post };
    return bare (v, 5);
}
inline std::vector<std::uint8_t> flangus (const EffectParams& p)
{
    const auto s = flangusfx::fromParams (p.data());
    return bare (s.data(), flangusfx::params); // eight i32 from the start (the first, the order, is no version)
}
inline std::vector<std::uint8_t> flanger (const EffectParams& p)
{
    const auto s = flangerfx::fromParams (p.data());
    return versioned (1, s.data(), flangerfx::params);
}
inline std::vector<std::uint8_t> phaser (const EffectParams& p)
{
    const auto s = phaserfx::fromParams (p.data());
    return versioned (1, s.data(), phaserfx::params);
}
inline std::vector<std::uint8_t> fruityChorus (const EffectParams& p)
{
    const auto s = fruitychorusfx::fromParams (p.data());
    return versioned (1, s.data(), fruitychorusfx::params);
}
inline std::vector<std::uint8_t> hyperChorus (const EffectParams& p)
{
    const auto s = hyperchorusfx::fromParams (p.data());
    return versioned (2, s.data(), hyperchorusfx::params, { 0, 0, 0, 0 });
}
inline std::vector<std::uint8_t> vintageChorus (const EffectParams& p)
{
    const auto s = vintagechorusfx::fromParams (p.data());
    return versioned (1, s.data(), vintagechorusfx::params);
}

// Fruity Reeverb 2: version 10001, the 15 controls, then the tempo-synced predelay and Mid/Side input bytes (66 bytes)
inline std::vector<std::uint8_t> reeverb2 (const EffectParams& p)
{
    const auto s = reeverb2::fromParams (p);
    return versioned (10001, s.p.data(), 15, { (std::uint8_t) (s.tempoPredelay ? 1 : 0), (std::uint8_t) (s.midSide ? 1 : 0) });
}
inline std::vector<std::uint8_t> reeverb1 (const EffectParams& p)
{
    const auto r = reeverb1::fromParams (p);
    return versioned (1, r.data(), reeverb1ParamCount);
}

// Emphasizer: version 2, its six controls, the loudness meter byte (on, as a new instance)
inline std::vector<std::uint8_t> emphasizerState (const EffectParams& p)
{
    std::array<int, emphasizer::numParams> r {};
    for (int k = 0; k < emphasizer::numParams; ++k)
        r[(std::size_t) k] = rawOf (p[(std::size_t) k], 0, emphasizer::rawMax[(std::size_t) k]);
    return versioned (2, r.data(), emphasizer::numParams, { 1 });
}
// Frequency Shifter: version 4, its ten controls, the flags word and the side-chain track (0 = none, a new instance's)
inline std::vector<std::uint8_t> frequencyShifter (const EffectParams& p)
{
    const auto r = raws (p, fsfl::rawMin, fsfl::rawMax);
    return versioned (4, r.data(), fsfl::numParams, { 0, 0, 0, 0, 0, 0, 0, 0 });
}
// Low Lifter: version 6, its 15 controls, then the editor's 18 bytes as every FL state has them
inline std::vector<std::uint8_t> lowLifter (const EffectParams& p)
{
    std::array<int, lowlifter::numParams> r {};
    for (int k = 0; k < lowlifter::numParams; ++k)
        r[(std::size_t) k] = rawOf (p[(std::size_t) k], 0, lowlifter::rawMax[(std::size_t) k]);
    return versioned (6, r.data(), lowlifter::numParams, { 1, 0, 3, 0, 0, 0, 3, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0 });
}

// Emphasis: version 10, its 13 controls (the envelope order 1-based), the UI page (0) and the word every FL state has as
// 1, then the loudness compensation, instant recovery and DC block bytes (67 bytes)
inline std::vector<std::uint8_t> emphasisState (const EffectParams& p)
{
    std::array<int, emphasis::numParams> r {};
    for (int k = 0; k < emphasis::numParams; ++k)
        r[(std::size_t) k] = emphasis::rawValue (k, p[(std::size_t) k]);
    auto d = versioned (10, r.data(), 13);
    putI32 (d, 4 + 4 * 13, 0);
    putI32 (d, 8 + 4 * 13, 1);
    d.push_back ((std::uint8_t) (r[13] != 0 ? 1 : 0));
    d.push_back ((std::uint8_t) (r[14] != 0 ? 1 : 0));
    d.push_back ((std::uint8_t) (r[15] != 0 ? 1 : 0));
    return d;
}

// ---- round 190y9: the next four, each the exact inverse of the import's reader, in the layout FL 2026 saves ----------
// Fruity Squeeze (REA_rodada29 §2.1): version 0 + the 12 raw controls, value = raw / the DFM maximum (FlEffects squeeze;
// 52 bytes, as all six FL 2026 presets)
inline std::vector<std::uint8_t> squeeze (const EffectParams& p)
{
    std::array<int, 12> r {};
    for (std::size_t k = 0; k < r.size(); ++k)
        r[k] = (int) std::lround (std::clamp (p[k], 0.0f, 1.0f) * squeezeMax[k]);
    return versioned (0, r.data(), 12);
}
// Vintage Phaser (REA_rodada29 §3.1): version 3, the 36 raw controls in VST order, the editor byte (149 bytes)
inline std::vector<std::uint8_t> vintagePhaser (const EffectParams& p) { return vintagePhaserToFl (p); }
// Pitch Shifter (REA_rodada61): version 7 (75 bytes, every FL 2026 preset)
inline std::vector<std::uint8_t> pitchShifter (const EffectParams& p) { return psfl::writeState (psfl::fromParams (p)); }
// LuxeVerb (REA_rodada60 §2.1): version 9 (211 bytes, FL 2026's Default preset's own version)
inline std::vector<std::uint8_t> luxeVerb (const EffectParams& p) { return luxeverb::writeState (luxeverb::fromParams (p)); }
} // namespace lynx::flstate
