#pragma once

// Issue #289 (round 190ya, a LYNX extra): the Surround Panner, EffectKind::surroundPanner. A 2D VBAP panner (core/Surround.h
// vbapGains, Pulkki 1997) over the ear-level ring of a 5.1 or 7.1 layout: it takes the mono sum of its input, (L+R)/2,
// and sends one feed per channel of the layout (LFE: its own send) out of its slot (Effect::setExtraOutput, one output
// per channel; core/Song.cpp slotSendTarget):
// - "Send to: Master" (default): feed k goes to Master channel k (the Master must have at least the layout's channels);
// - "Send to: insert N": feed k goes to insert N + k (a bed made with the 5.1 / 7.1 helper), before its effects and fader.
// Its own output is then silent (the source is heard only through the feeds). When it can't send (a stereo Master, the
// bed inserts missing), the feeds fold to stereo in its own output (ITU-R BS.775, the Master's fold-down), so the panner
// still pans on a stereo Master and in a stereo-only host.
// The gains move smoothly (a linear ramp over each block); nothing allocates after construction.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "core/Effects.h"
#include "core/Surround.h"

namespace lynx::surround
{
class PannerEffect final : public Effect
{
public:
    static constexpr int outputs = 8; // 7.1: L R C LFE Ls Rs Lrs Rrs (maxSlotSends)

    void prepare (double) noexcept override { reset(); }
    void reset() noexcept override
    {
        gains.fill (0.0f);
        fresh = true;
    }
    int tailSamples() const noexcept override { return 0; }

    void setExtraOutput (int output, float* left, float* right) noexcept override
    {
        if (output >= 0 && output < outputs)
            sends[(std::size_t) output] = { left, right };
    }

    void process (float* left, float* right, int n, const EffectParams& params, double) noexcept override
    {
        namespace p = panner;
        const auto channels = p::layoutChannels (params[p::layout]);
        std::array<float, maxChannels> target {};
        vbapGains (channels, p::azimuthDegrees (params[p::azimuth]), params[p::spread], target);
        const auto level = p::levelGain (params[p::level]);
        for (auto& g : target)
            g *= level;
        target[3] = std::clamp (params[p::lfe], 0.0f, 1.0f) * level; // (5.1 and 7.1: channel 4 is the LFE)
        if (fresh)
        {
            gains = target;
            fresh = false;
        }

        // it sends only when every channel of the layout has its feed (fruitySendsOf gives all of them or none); a host
        // that connects only some outputs gets the stereo fold-down, so nothing is lost
        auto sending = true;
        for (int k = 0; k < channels; ++k)
            sending = sending && sends[(std::size_t) k].first != nullptr;

        const auto step = 1.0f / (float) std::max (1, n);
        if (sending)
        {
            for (int k = 0; k < channels; ++k)
            {
                auto [l, r] = sends[(std::size_t) k];
                if (l == nullptr)
                    continue;
                const auto from = gains[(std::size_t) k], to = target[(std::size_t) k];
                const auto d = (to - from) * step;
                for (int i = 0; i < n; ++i)
                {
                    const auto v = 0.5f * (left[i] + right[i]) * (from + d * (float) (i + 1));
                    l[i] = v;
                    if (r != nullptr)
                        r[i] = v;
                }
            }
            std::memset (left, 0, sizeof (float) * (std::size_t) n);
            std::memset (right, 0, sizeof (float) * (std::size_t) n);
        }
        else
        {
            // fold the feeds to stereo in place: Lo = Σ fold(k).left · g_k · mono, Ro likewise
            float fromL = 0.0f, fromR = 0.0f, toL = 0.0f, toR = 0.0f;
            for (int k = 0; k < channels; ++k)
            {
                const auto f = foldGain (channels, k);
                fromL += f.left * gains[(std::size_t) k], fromR += f.right * gains[(std::size_t) k];
                toL += f.left * target[(std::size_t) k], toR += f.right * target[(std::size_t) k];
            }
            const auto dl = (toL - fromL) * step, dr = (toR - fromR) * step;
            for (int i = 0; i < n; ++i)
            {
                const auto mono = 0.5f * (left[i] + right[i]);
                left[i] = mono * (fromL + dl * (float) (i + 1));
                right[i] = mono * (fromR + dr * (float) (i + 1));
            }
        }
        gains = target;
        for (auto& s : sends)
            s = { nullptr, nullptr }; // (set again before every block that sends)
    }

private:
    std::array<float, maxChannels> gains {};
    std::array<std::pair<float*, float*>, outputs> sends {};
    bool fresh = true;
};
} // namespace lynx::surround
