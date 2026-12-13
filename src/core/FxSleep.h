#pragma once

// Round 190yf (0.1.35 audit B2: native effects that cost CPU in silence): an effect that has heard nothing since its
// last reset() sleeps, bit for bit.
//
// What may be skipped, and why it is exact: after reset() an effect's state only moves with its settings and time
// (smoothers gliding to their targets, a control counter), never with sound it has not heard. Once its input and its
// output have been exact zeros (+0.0f, every bit) for `hold` samples with the same settings and tempo, that state is at
// rest: a further block of zeros would leave it as it is and write zeros. Such a block is skipped (the buffer already
// holds those zeros). Any other bit of input, a new setting or tempo, a parameter set outside process() (wake()) or a
// side input with sound runs the effect again, from the state it would have had. Sound ends the "clean" state until the
// next reset() (a tail after sound keeps running: an effect may call rested() when it knows its state is back at rest).
//
// Each effect that uses it holds a Guard and calls, in process():
//     fxsleep::Pass restPass (restGuard, l, r, n, params, bpm);
//     if (restPass.skip()) return;
// restGuard.prepare (rate) / reset() in its prepare() / reset(), and the hooks its other inputs need (side(), playing(),
// notes(), wake()). A Guard made FreshOnly is clean only when new (an effect whose reset() keeps some state). The kinds that use it were checked bit for bit by tools/sleepcheck.cpp (sleep on /
// off, random settings, odd and changing block sizes, settings and tempo changed in the silence, a transport reset after
// sound). LYNX_FX_SLEEP=off (or setEnabled (false)) runs every block, for A/B.

#include "core/Song.h" // EffectParams

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace lynx::fxsleep
{
inline std::atomic<int>& enabledFlag() noexcept
{
    static std::atomic<int> flag { [] {
        const char* v = std::getenv ("LYNX_FX_SLEEP");
        return v != nullptr && (std::strcmp (v, "off") == 0 || std::strcmp (v, "0") == 0) ? 0 : 1;
    }() };
    return flag;
}
inline bool enabled() noexcept { return enabledFlag().load (std::memory_order_relaxed) != 0; }
inline void setEnabled (bool on) noexcept { enabledFlag().store (on ? 1 : 0, std::memory_order_relaxed); }

// blocks skipped by every Guard (tools and tests: did anything sleep?)
inline std::atomic<std::uint64_t>& skippedBlocks() noexcept
{
    static std::atomic<std::uint64_t> count { 0 };
    return count;
}

// for an effect that ignores its settings
inline const EffectParams& noParams() noexcept
{
    static const EffectParams none {};
    return none;
}

// Every bit of both channels zero (+0.0f). Stops at the first 16-sample chunk with another bit.
inline bool zeros (const float* l, const float* r, int n) noexcept
{
    int i = 0;
    for (; i + 16 <= n; i += 16)
    {
        std::uint32_t a[16], b[16], any = 0;
        std::memcpy (a, l + i, sizeof (a));
        std::memcpy (b, r + i, sizeof (b));
        for (int k = 0; k < 16; ++k)
            any |= a[k] | b[k];
        if (any != 0)
            return false;
    }
    for (; i < n; ++i)
    {
        std::uint32_t a, b;
        std::memcpy (&a, l + i, 4);
        std::memcpy (&b, r + i, 4);
        if ((a | b) != 0)
            return false;
    }
    return true;
}

class Guard
{
public:
    // samples of zeros in and out, with the same settings, before the effect sleeps (from the start of the block that
    // ends them): long enough for every smoother of a LYNX effect to have stopped (the longest glide is under 0.5 s)
    explicit Guard (double holdSeconds = 1.0) noexcept : holdSeconds (holdSeconds) {}
    // freshOnly: the effect's reset() leaves some of its state (a follower, a smoother) as it was, so only a new effect
    // counts as clean (sleepcheck found its sleep after a reset not bit-exact)
    struct FreshOnly {};
    explicit Guard (FreshOnly, double holdSeconds = 1.0) noexcept : holdSeconds (holdSeconds), resetCleans (false) {}

    void prepare (double sampleRate) noexcept
    {
        hold = (std::int64_t) (sampleRate * holdSeconds) + 1;
        reset();
    }
    // the effect's reset(): its state is its own again (nothing heard)
    void reset() noexcept
    {
        if (resetCleans)
            clean = true;
        quiet = 0;
        known = false;
    }
    // the effect's setSidechain / setSidechain2 (k 0 / 1): a side input it reads; sound there runs the block and ends the
    // clean state (null = none)
    void side (int k, const float* l, const float* r) noexcept
    {
        sideL[k & 1] = l;
        sideR[k & 1] = r;
    }
    // the effect's setPlaying: a change of the transport runs the next block (the effect may start or end something)
    void playing (bool on) noexcept
    {
        if (on != wasPlaying)
            quiet = 0;
        wasPlaying = on;
    }
    // the effect's setHeldNotes: other held notes run the next block (only worked out while clean)
    void notes (const void* masks, std::size_t bytes) noexcept
    {
        if (! clean)
            return;
        std::uint64_t h = 1469598103934665603ull;
        const auto* b = static_cast<const unsigned char*> (masks);
        for (std::size_t i = 0; i + 8 <= bytes; i += 8)
        {
            std::uint64_t w;
            std::memcpy (&w, b + i, 8);
            h = (h ^ w) * 1099511628211ull;
        }
        if (h != notesHash)
            quiet = 0;
        notesHash = h;
    }
    // a parameter set outside process() (automation of a plugin-style parameter, a timed point): run the next block
    void wake() noexcept { quiet = 0; }
    // the effect's own exact test, after a tail: its whole state is back where zeros leave it as it is (round 190yf)
    void rested() noexcept
    {
        if (! clean)
        {
            clean = true;
            quiet = 0;
            known = false;
        }
    }

private:
    friend class Pass;
    double holdSeconds;
    std::int64_t hold = 48001, quiet = 0;
    bool clean = true, known = false, resetCleans = true;
    EffectParams params {};
    double bpm = 0.0;
    bool wasPlaying = false;
    std::uint64_t notesHash = 0;
    const float* sideL[2] {};
    const float* sideR[2] {};
};

// One process() call: decides whether the block may be skipped and, when it runs, counts its zeros afterwards.
class Pass
{
public:
    Pass (Guard& g, float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
        : g (g), l (l), r (r), n (n), p (p), bpm (bpm)
    {
        silentIn = g.clean && zeros (l, r, n);
        for (int k = 0; k < 2 && silentIn; ++k)
            if (g.sideL[k] != nullptr || g.sideR[k] != nullptr)
                if (g.sideL[k] == nullptr || g.sideR[k] == nullptr || ! zeros (g.sideL[k], g.sideR[k], n))
                    silentIn = false;
        inZero = silentIn && n > 0 && enabled();
    }
    bool skip() noexcept
    {
        if (! inZero || g.quiet < g.hold || ! same())
            return false;
        skipped = true;
        skippedBlocks().fetch_add (1, std::memory_order_relaxed);
        return true;
    }
    ~Pass()
    {
        if (skipped)
            return;
        if (! inZero)
        {
            // sound in (main or side): the state now carries it (zeros in with the switch off: still clean)
            if (! silentIn)
                g.clean = false;
            g.quiet = 0;
            return;
        }
        if (! same())
        {
            g.params = p;
            g.bpm = bpm;
            g.known = true;
            g.quiet = 0;
        }
        g.quiet = zeros (l, r, n) ? g.quiet + n : 0;
    }

private:
    bool same() const noexcept { return g.known && g.bpm == bpm && std::memcmp (g.params.data(), p.data(), sizeof (EffectParams)) == 0; }

    Guard& g;
    float* l;
    float* r;
    int n;
    const EffectParams& p;
    double bpm;
    bool silentIn = false, inZero = false, skipped = false;
};
} // namespace lynx::fxsleep
