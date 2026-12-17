#pragma once

// Dither for exporting at lower bit depths: ±1 LSB TPDF noise with 2nd-order noise shaping
// (pushes quantization noise into the highs), like FL's 16-bit export
// (docs/analise/REA_rodada2.md §5). Quantizes in place; the writer just repeats the same math.
//
// Round 160: JUCE's writers turn floats into int32 with (2^31 − 1)·x, rounded, and then drop the low bits (truncation).
// For a value already on the k/2^(bits−1) grid that lands just below k·2^(32−bits) once |k| passes half scale, and the
// truncation then writes k − 1: every positive sample above −6 dBFS came out 1 LSB low (an asymmetric error the dither
// can't hide). The output therefore sits half an LSB above the grid point; truncation then gives exactly k for any
// k and either sign (writerBias). Half, not a quarter: at 24 bits a quarter LSB is below a float's resolution near full
// scale and was rounded away. The noise-shaping error uses the grid value itself.
//
// Round 190zk (audit E-dither e6798c): auto-blank, as mastering dithers do. Digital silence stays digital silence: once the
// input has been exact zeros for blankAfter samples (0.7 ms at 44.1 kHz), those zeros are written as zeros (no dither
// noise) and the shaper's error is cleared, so a silent intro, a gap or the end of a 16-bit file is exact zero (before:
// 28,903 of 44,100 samples of a silent second were ±1-2 LSB). A run of zeros reaching the end of one call carries into the
// next; only its first samples before the count is reached (at most blankAfter − 1) are dithered as before. Music is never
// touched: a single zero sample inside sound is dithered as before.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

namespace lynx
{
// Round 190zu-C (E-dither ce698a, owner decision 11 = (a)): the export's dither kinds. tpdf and shaped are FL's (FL's
// "Dithering" box = shaped, REA_rodada2 §5 FUN_012c7510) and unchanged, bit for bit. Two more, export-only:
// - rectangular: ±½ LSB uniform (RPDF) noise, no shaping (Live's "Rectangular");
// - psycho: TPDF ±1 LSB inside a 9-tap error-feedback loop with Wannamaker's F-weighted noise-transfer filter (R. A.
//   Wannamaker, "Psychoacoustically Optimal Noise Shaping", JAES 40 (7/8), 1992: the published 44.1 kHz coefficients,
//   also SoX's "f-weighted" shaper). Noise moves out of 2–5 kHz, where hearing is most sensitive, to the top octave.
//   Not POW-r (a licensed algorithm, not used). The filter is designed for 44.1 kHz and fits 48 kHz too (the notch moves
//   up 9 %); at any other rate psycho falls back to the 2nd-order shaper (shaped).
//
// Round 190zu-C (owner decision, recommended option taken): FL's "Dithering" box (= the export's "TPDF + noise shaping",
// kind shaped) at 16 bit is FL's own law [DECOMP FLEngine 2026 FUN_012c7510 / FUN_012c7690, called by the render's block
// writer FUN_00c4d260 for 16-bit files only; lynx-work/engine035j_190zu/c/EVIDENCE.md §Q3]: per channel
//   n = trunc(rand32 · 0.49999999976716936) (MT19937), y = x·32767 + ½(2e1 − e2), q = floor(y + ½ + (n − n_prev)·2^−31),
//   e2 = e1, e1 = y − q (float32), q clipped to [−32768, 32767]
// — one uniform sequence's first difference as the ±1 LSB TPDF (high-passed), the error fed back through
// NTF 1 − z⁻¹ + ½z⁻², FL's 32767 scale. Before: white TPDF and NTF (1 − z⁻¹)² at 32768 (still used at 24 bit, which FL
// never dithers, and by the bool constructor). LYNX keeps its auto-blank on digital silence (round 190zk). Not bit-exact
// with a given FL render: FL's generator state at the render's start is not known (a deterministic MT19937 per channel).
enum class DitherKind : int { tpdf, shaped, rectangular, psycho };

class Dither
{
public:
    explicit Dither (int bits, bool noiseShaping = true) : scale ((float) (1 << (bits - 1))), shaping (noiseShaping), bias (0.5f / scale) {}
    Dither (int bits, DitherKind k, double sampleRate = 44100.0)
        : scale ((float) (1 << (bits - 1))), shaping (k == DitherKind::shaped), bias (0.5f / scale), kind (k), flLaw (k == DitherKind::shaped && bits == 16)
    {
        fl[1].rng.seed (5490u); // (FL draws both channels from one generator: here each has its own, not the same numbers)
        if (kind == DitherKind::psycho && sampleRate != 44100.0 && sampleRate != 48000.0)
        {
            kind = DitherKind::shaped; // (the F-weighted filter is designed for 44.1 kHz; see above)
            shaping = true;
        }
    }

    // Wannamaker's 9-coefficient F-weighted filter (44.1 kHz): the noise transfer is 1 − Σ c[k] z^−(k+1)
    static constexpr double fWeighted[9] { 2.412, -3.370, 3.937, -4.174, 3.353, -2.205, 1.281, -0.569, 0.0847 };

    // what process() adds to each quantized value so JUCE's float → int conversion keeps it (see above)
    float writerBias() const noexcept { return bias; }

    static constexpr int blankAfter = 32; // (round 190zk) exact zeros in a row before the dither goes quiet

    void process (float* samples, int n, int channel) noexcept
    {
        if (kind == DitherKind::rectangular || kind == DitherKind::psycho || flLaw)
        {
            processMore (samples, n, channel);
            return;
        }
        auto& e1 = error1[channel & 1];
        auto& e2 = error2[channel & 1];
        auto& zeros = zeroRun[channel & 1];

        for (int i = 0; i < n; ++i)
        {
            // round 190zk: auto-blank (see above); a run of zeros long enough, counted on into this call, is written as zeros
            if (samples[i] == 0.0f)
            {
                if (zeros < blankAfter)
                {
                    auto end = i;
                    while (end < n && samples[end] == 0.0f && zeros + (end - i) < blankAfter)
                        ++end;
                    if (zeros + (end - i) >= blankAfter)
                        zeros = blankAfter; // (the run is long enough from its first sample here on)
                }
                if (zeros >= blankAfter)
                {
                    e1 = e2 = 0.0f;
                    samples[i] = bias;
                    continue;
                }
                ++zeros;
            }
            else
                zeros = 0;
            const auto shaped = shaping ? samples[i] - (2.0f * e1 - e2) : samples[i];
            const auto tpdf = (random() - random()) / scale; // triangular, ±1 LSB
            auto q = std::round ((shaped + tpdf) * scale) / scale;
            q = q > 1.0f - 1.0f / scale ? 1.0f - 1.0f / scale : (q < -1.0f ? -1.0f : q);
            e2 = e1;
            e1 = q - shaped;
            samples[i] = q + bias;
        }
    }

private:
    // round 190zu-C: rectangular and psycho (the same auto-blank and writer bias as above)
    void processMore (float* samples, int n, int channel) noexcept
    {
        auto* e = history[channel & 1];
        auto& zeros = zeroRun[channel & 1];
        const auto top = 1.0f - 1.0f / scale;
        for (int i = 0; i < n; ++i)
        {
            if (samples[i] == 0.0f)
            {
                if (zeros < blankAfter)
                {
                    auto end = i;
                    while (end < n && samples[end] == 0.0f && zeros + (end - i) < blankAfter)
                        ++end;
                    if (zeros + (end - i) >= blankAfter)
                        zeros = blankAfter;
                }
                if (zeros >= blankAfter)
                {
                    for (int k = 0; k < 9; ++k)
                        e[k] = 0.0;
                    fl[channel & 1].e1 = fl[channel & 1].e2 = 0.0f;
                    samples[i] = bias;
                    continue;
                }
                ++zeros;
            }
            else
                zeros = 0;
            if (flLaw) // (round 190zu-C: FL's 16-bit law, see above)
            {
                auto& st = fl[channel & 1];
                st.nPrev = st.n;
                st.n = (std::int32_t) ((double) st.rng() * 0.49999999976716936);
                const auto y = samples[i] * 32767.0f + ((st.e1 + st.e1) - st.e2) * 0.5f;
                auto q = (std::int32_t) std::floor (y + 0.5f + (float) (st.n - st.nPrev) * 4.656612873e-10f);
                st.e2 = st.e1;
                st.e1 = y - (float) q;
                q = q < -32768 ? -32768 : (q > 32767 ? 32767 : q);
                samples[i] = (float) q / 32768.0f + bias;
                continue;
            }
            if (kind == DitherKind::rectangular)
            {
                const auto rpdf = (random() - 0.5f) / scale; // uniform, ±½ LSB
                auto q = std::round ((samples[i] + rpdf) * scale) / scale;
                q = q > top ? top : (q < -1.0f ? -1.0f : q);
                samples[i] = q + bias;
                continue;
            }
            double feedback = 0.0;
            for (int k = 0; k < 9; ++k)
                feedback += fWeighted[k] * e[k];
            const auto shaped = (double) samples[i] - feedback;
            const auto tpdf = (double) (random() - random()) / (double) scale;
            auto q = std::round ((shaped + tpdf) * (double) scale) / (double) scale;
            q = q > (double) top ? (double) top : (q < -1.0 ? -1.0 : q);
            for (int k = 8; k > 0; --k)
                e[k] = e[k - 1];
            // (the error is bounded: a clipped peak would otherwise feed a large error back into the 9-tap loop)
            e[0] = std::clamp (q - shaped, -4.0 / (double) scale, 4.0 / (double) scale);
            samples[i] = (float) q + bias;
        }
    }

    float random() noexcept // 0..1, xorshift (deterministic)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float) (state >> 8) * (1.0f / 16777216.0f);
    }

    float scale;
    bool shaping = true;
    float bias = 0.0f;
    float error1[2] {}, error2[2] {};
    int zeroRun[2] {}; // (round 190zk) exact zeros in a row so far (blankAfter: the run is written as zeros)
    DitherKind kind = DitherKind::shaped; // (round 190zu-C; the bool constructor: tpdf / shaped through `shaping`)
    double history[2][9] {};             // (round 190zu-C) psycho: the last nine quantisation errors per channel
    bool flLaw = false;                  // (round 190zu-C) shaped at 16 bit: FL's law
    struct FlState
    {
        std::mt19937 rng { 5489u }; // (MT19937's default seed)
        std::int32_t n = 0, nPrev = 0;
        float e1 = 0.0f, e2 = 0.0f;
    };
    FlState fl[2];
    std::uint32_t state = 0x9E3779B9u;
};
} // namespace lynx
