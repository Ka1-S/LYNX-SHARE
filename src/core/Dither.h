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

#include <cmath>
#include <cstdint>

namespace lynx
{
class Dither
{
public:
    explicit Dither (int bits, bool noiseShaping = true) : scale ((float) (1 << (bits - 1))), shaping (noiseShaping), bias (0.5f / scale) {}

    // what process() adds to each quantized value so JUCE's float → int conversion keeps it (see above)
    float writerBias() const noexcept { return bias; }

    static constexpr int blankAfter = 32; // (round 190zk) exact zeros in a row before the dither goes quiet

    void process (float* samples, int n, int channel) noexcept
    {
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
    std::uint32_t state = 0x9E3779B9u;
};
} // namespace lynx
