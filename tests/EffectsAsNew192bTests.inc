// Round 192b: an effect's reset() ("Stop sound", the option "Reset plugins on transport", a real-time export's clean start) leaves the unit as a new
// one: what it plays next is, sample for sample, what a new unit with the same settings plays. For every kind: 20 settings (the default and 19 random ones; every
// second one at engine revision 0, as in an old project),
// noise with pauses, a sidechain, notes, blocks of uneven length and another tempo before the reset; once with the slot's own settings only ("own"),
// once with others before them, as automation does ("moved"). Two new units never differ from each other, so a difference is what reset() left behind.

#include "core/NativeEngines.h"

namespace asnew192b
{
using namespace lynx;

// the kinds whose reset() leaves something behind; whoever repairs one takes its line out. A reset that leaves something ON PURPOSE (FL's does) stays
// here with the reason beside it
struct NotYet
{
    EffectKind kind;
    const char* why;
};
const std::vector<NotYet>& notYet()
{
    static const std::vector<NotYet> list {
        // not looked at yet (round 193a)
        { EffectKind::compressor, "plays the next sound differently" },
        { EffectKind::filter, "plays the next sound differently" },
        { EffectKind::vintagePhaser, "gives out something a new one does not" },
        { EffectKind::fruityLimiter, "plays the next sound differently" },
        { EffectKind::fruityWaveShaper, "plays the next sound differently" },
        { EffectKind::reeverb2, "plays the next sound differently" },
        { EffectKind::reeverb1, "silence is 3e-30 apart (Reeverb2.cpp, the engine both share)" },
        { EffectKind::stereoShaper, "gives out something a new one does not" },
        { EffectKind::stereoEnhancer, "gives out something a new one does not" },
        { EffectKind::transientProcessor, "gives out something a new one does not" },
        { EffectKind::hyperChorus, "gives out something a new one does not" },
        { EffectKind::vintageChorus, "gives out something a new one does not" },
        { EffectKind::fruityPanOMatic, "plays the next sound differently" },
        { EffectKind::fruityBloodOverdrive, "gives out something a new one does not" },
        { EffectKind::grossBeat, "plays the next sound differently" },
        { EffectKind::luxeVerb, "gives out something a new one does not" },
        { EffectKind::flPitchShifter, "plays the next sound differently" },
        { EffectKind::fruityFastLP, "gives out something a new one does not" },
        { EffectKind::fruityFreeFilter, "gives out something a new one does not" },
        { EffectKind::fruityFilter, "gives out something a new one does not" },
        { EffectKind::multibandDelay, "gives out something a new one does not" },
        { EffectKind::emphasizer, "gives out something a new one does not" },
        { EffectKind::flFrequencyShifter, "gives out something a new one does not" },
        { EffectKind::flLowLifter, "gives out something a new one does not" },
        { EffectKind::flCenter, "gives out something a new one does not" },
        { EffectKind::flBassBoost, "gives out something a new one does not" },
        { EffectKind::fl7BandEq, "gives out something a new one does not" },
        { EffectKind::flDelay1, "gives out something a new one does not" },
        { EffectKind::flEmphasis, "gives out something a new one does not" },
        { EffectKind::flTransporter, "plays the next sound differently" },
        { EffectKind::pocketSpacer, "plays the next sound differently" },
        { EffectKind::pocketWowFlutter, "plays the next sound differently" },
        { EffectKind::pocketFlanger, "plays the next sound differently" },
        { EffectKind::pocketTremolo, "plays the next sound differently" },
        { EffectKind::pocketWaveshaper, "gives out something a new one does not" },
        { EffectKind::pocketReverbClassic, "plays the next sound differently" },
        { EffectKind::pocketReverb2, "plays the next sound differently" },
        { EffectKind::pocketReverb, "plays the next sound differently" },
        { EffectKind::orbit, "on purpose: the voice law's sweep runs on, as the reference's does (EchoSuite.cpp, Orbit::prepare)" },
    };
    return list;
}

void play (Effect& effect, const EffectParams& params, unsigned seed, double seconds, double bpm, std::vector<float>* kept, bool silence = false)
{
    std::mt19937 random (seed);
    std::uniform_real_distribution<float> noise (-0.7f, 0.7f);
    std::vector<float> l (512), r (512), sideL (512), sideR (512);
    const auto all = (long) (seconds * 48000.0);
    long at = 0;
    for (int b = 0; at < all; ++b)
    {
        const auto n = kept != nullptr ? 512 : b % 5 == 4 ? 37 : b % 7 == 3 ? 200 : 512;
        const auto sounds = ! silence && (b / 20) % 3 != 2, side = ! silence && (b / 8) % 2 != 0;
        for (int i = 0; i < n; ++i)
        {
            l[(std::size_t) i] = sounds ? noise (random) : 0.0f;
            r[(std::size_t) i] = sounds ? noise (random) : 0.0f;
            sideL[(std::size_t) i] = side ? noise (random) : 0.0f;
            sideR[(std::size_t) i] = sideL[(std::size_t) i] * 0.5f;
        }
        if (! silence && b % 30 == 5)
            effect.midiNote (60 + b % 12, 100, 0);
        if (! silence && b % 30 == 20)
            effect.midiNote (60 + (b - 15) % 12, 0, 0);
        effect.setPlaying (true);
        effect.setSongPosition ((double) at / 48000.0 * bpm / 60.0 * (double) ppq);
        effect.setSidechain (sideL.data(), sideR.data());
        effect.process (l.data(), r.data(), n, params, bpm);
        at += n;
        if (kept != nullptr)
        {
            kept->insert (kept->end(), l.begin(), l.begin() + n);
            kept->insert (kept->end(), r.begin(), r.begin() + n);
        }
    }
}

// how many of the 20 settings differ, "own" and "moved", and by how much at most; `alike`: two new units played the same each time
struct Found
{
    int own = 0, moved = 0, made = 0, silent = 0; // (`made`: made with other settings than the slot has now)
    double most = 0.0, left = 0.0; // (`silent`, `left`: with silence going in afterwards)
    bool alike = true, there = false;
};

Found look (EffectKind kind)
{
    Found found;
    auto slot = makeEffectSlot (kind);
    const auto usual = slot.params;
    const auto newest = slot.engineRev;
    std::mt19937 random (77u + (unsigned) kind);
    std::uniform_real_distribution<float> value (0.0f, 1.0f);
    const auto make = [&slot] {
        auto effect = makeEffect (slot);
        if (effect != nullptr)
            effect->prepare (48000.0);
        return effect;
    };
    for (unsigned set = 0; set < 20; ++set)
    {
        auto own = usual, other = usual;
        if (set > 0)
            for (auto& v : own)
                if (value (random) < 0.5f)
                    v = value (random);
        for (auto& v : other)
            if (value (random) < 0.6f)
                v = value (random);
        slot.params = own;
        slot.engineRev = set % 2 == 0 ? newest : 0; // (every second one as in an old project)
        std::vector<float> fresh, again, afterOwn, afterMoved;
        const auto first = make(), second = make(), a = make(), b = make();
        if (first == nullptr)
            return found;
        found.there = true;
        play (*first, own, 9 + set, 0.4, 128.0, &fresh);
        play (*second, own, 9 + set, 0.4, 128.0, &again);
        // (by value: -0 and +0 are one silence)
        const auto same = [] (const std::vector<float>& x, const std::vector<float>& y) { return x == y || std::memcmp (x.data(), y.data(), x.size() * sizeof (float)) == 0; };
        found.alike = found.alike && same (fresh, again);
        play (*a, own, 50 + set, 0.4, 140.0, nullptr);
        a->reset();
        play (*a, own, 9 + set, 0.4, 128.0, &afterOwn);
        play (*b, other, 1 + set, 0.3, 97.0 + set * 5, nullptr);
        play (*b, own, 50 + set, 0.2, 140.0, nullptr);
        b->reset();
        play (*b, own, 9 + set, 0.4, 128.0, &afterMoved);
        const auto differs = [&] (const std::vector<float>& x) {
            if (same (x, fresh))
                return 0;
            for (std::size_t i = 0; i < x.size(); ++i)
                found.most = std::max (found.most, (double) std::abs (x[i] - fresh[i]));
            return 1;
        };
        slot.params = other;
        const auto c = make();
        play (*c, other, 3 + set, 0.3, 110.0, nullptr);
        play (*c, own, 50 + set, 0.2, 140.0, nullptr);
        c->reset();
        const auto sameLatency = c->latencySamples() == first->latencySamples();
        std::vector<float> afterMade;
        play (*c, own, 9 + set, 0.4, 128.0, &afterMade);
        found.made += same (afterMade, fresh) && sameLatency ? 0 : 1;
        found.own += differs (afterOwn);
        found.moved += differs (afterMoved);
        // nothing of the old sound: with silence going in, it gives out what a new one does (its own hiss, or nothing)
        const auto d = make(), e = make();
        std::vector<float> quiet, afterSound;
        play (*d, own, 0, 0.6, 128.0, &quiet, true);
        play (*e, other, 1 + set, 0.3, 97.0, nullptr);
        play (*e, own, 50 + set, 0.4, 140.0, nullptr);
        e->reset();
        play (*e, own, 0, 0.6, 128.0, &afterSound, true);
        if (! same (quiet, afterSound))
        {
            ++found.silent;
            for (std::size_t i = 0; i < quiet.size(); ++i)
                found.left = std::max (found.left, (double) std::abs (quiet[i] - afterSound[i]));
        }
    }
    return found;
}

// (in four parts: they run beside each other)
void part (int which)
{
    int looked = 0;
    for (int k = which; k <= (int) EffectKind::surroundPanner; k += 4)
    {
        const auto kind = (EffectKind) k;
        // (a hosted plugin; ones that hold other units or a recording: their units are looked at by themselves)
        if (kind == EffectKind::plugin || kind == EffectKind::patcher || kind == EffectKind::parallel || kind == EffectKind::edison || kind == EffectKind::newtone
            || kind == EffectKind::newtime || kind == EffectKind::scratcher)
            continue;
        const auto found = look (kind);
        if (! found.there)
            continue;
        ++looked;
        const auto name = natives::effectMenuName (kind);
        const auto listed = std::find_if (notYet().begin(), notYet().end(), [kind] (const NotYet& n) { return n.kind == kind; });
        const auto known = listed != notYet().end();
        if (! found.alike)
            std::printf ("  %s (kind %d): two new units play differently, so nothing is told\n", name.c_str(), k);
        CHECK (found.alike);
        const auto right = found.own == 0 && found.moved == 0 && found.silent == 0;
        if (! right || known)
            std::printf ("  %s (kind %d): after reset() unlike a new one with %d of 20 settings, with others before %d of 20, at most %.1e, in silence %d of 20, at most %.1e%s%s\n", name.c_str(), k, found.own, found.moved,
                         found.most, found.silent, found.left, ! known ? "" : right ? "; as new now, take it out of the list; it said: " : "; in the list: ", known ? listed->why : "");
        CHECK (right || known);
        // what an export's start goes by (AudioEngine::resetInPlace)
        CHECK (asNewAfterReset (kind) == ! known);
        if (found.made > 0 && ! known && ! keepsWhatItWasMadeWith (kind))
            std::printf ("  %s (kind %d): made with other settings, it is unlike a new one after reset() with %d of 20: keepsWhatItWasMadeWith has to say so\n", name.c_str(), k, found.made);
        CHECK (found.made == 0 || known || keepsWhatItWasMadeWith (kind));
    }
    CHECK (looked > 30);
}
} // namespace asnew192b

TEST (effects_are_as_new_after_a_reset_1) { asnew192b::part (0); }
TEST (effects_are_as_new_after_a_reset_2) { asnew192b::part (1); }
TEST (effects_are_as_new_after_a_reset_3) { asnew192b::part (2); }
TEST (effects_are_as_new_after_a_reset_4) { asnew192b::part (3); }
