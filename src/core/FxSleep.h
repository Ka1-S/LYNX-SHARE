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

#if defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
#endif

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

// Every bit of both channels zero (+0.0f). Stops at the first 32-sample chunk with another bit. SSE2 where there is
// one (x86-64 always), 64-bit words elsewhere.
inline bool zeros (const float* l, const float* r, int n) noexcept
{
    int i = 0;
#if defined(__SSE2__) || defined(_M_X64)
    for (; i + 32 <= n; i += 32)
    {
        __m128i a = _mm_setzero_si128();
        for (int k = 0; k < 32; k += 4)
            a = _mm_or_si128 (a, _mm_or_si128 (_mm_castps_si128 (_mm_loadu_ps (l + i + k)), _mm_castps_si128 (_mm_loadu_ps (r + i + k))));
        if (_mm_movemask_epi8 (_mm_cmpeq_epi8 (a, _mm_setzero_si128())) != 0xffff)
            return false;
    }
#else
    for (; i + 32 <= n; i += 32)
    {
        std::uint64_t a[16], b[16], any = 0;
        std::memcpy (a, l + i, sizeof (a));
        std::memcpy (b, r + i, sizeof (b));
        for (int k = 0; k < 16; ++k)
            any |= a[k] | b[k];
        if (any != 0)
            return false;
    }
#endif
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
        skipped = 0;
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
    // Round 190zq: whether the guard counts the effect's state as clean now (nothing heard since its reset() or rested())
    bool isClean() const noexcept { return clean; }
    // Round 190zq: the effect's own word that its state now holds something zeros in do not take away (a noise source it
    // feeds into its own lines while its output may still be zeros, e.g. a muted wet): not clean until its next reset()
    // or rested(), whatever its input and output were
    void dirty() noexcept
    {
        clean = false;
        quiet = 0;
    }
    // Round 190yp: the samples skipped since the last call (the blocks this Guard slept through). An effect whose rest
    // still moves with time alone (an LFO turning, a write index) replays exactly that much of it when it runs again, at
    // the start of its next block that is not skipped; reset() forgets them (the state starts again).
    std::int64_t takeSkipped() noexcept
    {
        const auto s = skipped;
        skipped = 0;
        return s;
    }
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

    // Round 190yy: the effect's own proof that its whole state is, right now, a fixed point of zeros under these settings
    // and tempo (a block of zeros in changes nothing and writes zeros: e.g. a gated module that has stopped and renders
    // nothing). The next block of zeros with the same settings and tempo is skipped at once, without the hold.
    void restingNow (const EffectParams& p, double tempo) noexcept
    {
        clean = true;
        known = true;
        params = p;
        bpm = tempo;
        quiet = hold;
        pending = false; // (this block's own count would only lower it again)
    }

    // one process() call (through Pass): whether this block may be skipped. Out of line past the first test, so an effect
    // that has heard sound pays one load and one branch, and its own loop keeps its registers.
    bool begin (float* l, float* r, int n, const EffectParams& p, double tempo) noexcept
    {
        pending = clean;
        return clean && beginClean (l, r, n, p, tempo);
    }
    void end() noexcept
    {
        if (pending)
            endClean();
    }

private:
#if defined(__GNUC__) || defined(__clang__)
    __attribute__ ((noinline))
#endif
    bool beginClean (float* l, float* r, int n, const EffectParams& p, double tempo) noexcept
    {
        blockL = l, blockR = r, blockN = n, blockP = &p, blockBpm = tempo;
        silentIn = zeros (l, r, n);
        for (int k = 0; k < 2 && silentIn; ++k)
            if (sideL[k] != nullptr || sideR[k] != nullptr)
                if (sideL[k] == nullptr || sideR[k] == nullptr || ! zeros (sideL[k], sideR[k], n))
                    silentIn = false;
        inZero = silentIn && n > 0 && enabled();
        if (! inZero || quiet < hold || ! same (p, tempo))
            return false;
        pending = false; // skipped: nothing to count
        skipped += n;
        skippedBlocks().fetch_add (1, std::memory_order_relaxed);
        return true;
    }
#if defined(__GNUC__) || defined(__clang__)
    __attribute__ ((noinline))
#endif
    void endClean() noexcept
    {
        pending = false;
        if (! inZero)
        {
            // sound in (main or side): the state now carries it (zeros in with the switch off: still clean)
            if (! silentIn)
                clean = false;
            quiet = 0;
            return;
        }
        if (! same (*blockP, blockBpm))
        {
            params = *blockP;
            bpm = blockBpm;
            known = true;
            quiet = 0;
        }
        quiet = zeros (blockL, blockR, blockN) ? quiet + blockN : 0;
    }
    bool same (const EffectParams& p, double tempo) const noexcept
    {
        return known && bpm == tempo && std::memcmp (params.data(), p.data(), sizeof (EffectParams)) == 0;
    }

    float* blockL = nullptr;
    float* blockR = nullptr;
    int blockN = 0;
    const EffectParams* blockP = nullptr;
    double blockBpm = 0.0;
    bool pending = false, silentIn = false, inZero = false;

    double holdSeconds;
    std::int64_t hold = 48001, quiet = 0, skipped = 0;
    bool clean = true, known = false, resetCleans = true;
    EffectParams params {};
    double bpm = 0.0;
    bool wasPlaying = false;
    std::uint64_t notesHash = 0;
    const float* sideL[2] {};
    const float* sideR[2] {};
};

// One process() call: decides whether the block may be skipped and, when it runs, counts its zeros afterwards (at
// the end of the scope: every return of process()).
class Pass
{
public:
    Pass (Guard& g, float* l, float* r, int n, const EffectParams& p, double bpm) noexcept : g (g), skipIt (g.begin (l, r, n, p, bpm)) {}
    bool skip() const noexcept { return skipIt; }
    ~Pass() { g.end(); }
    Pass (const Pass&) = delete;
    Pass& operator= (const Pass&) = delete;

private:
    Guard& g;
    bool skipIt;
};
} // namespace lynx::fxsleep
