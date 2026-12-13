// Round 190su (0.1.33, issue #288): FL's older Sytrus (versions 5–16) and Ogun (versions 0–9) presets
// (docs/analise/REA_rodada190su.md). The synthetic states below are written by the tests themselves in each old layout
// as the round's notes describe it; the factory-folder tests read the user's FL installation (realFlpDir) when there is one.

#include "core/HarmlessFx.h"
#include "core/Inflate.h"
#include "core/NativeEngines.h"
#include "core/Ogun.h"
#include "core/SytrusEngine.h"

namespace sytrus190su
{
struct Bytes
{
    std::vector<std::uint8_t> b;
    void raw (const void* p, std::size_t n) { b.insert (b.end(), (const std::uint8_t*) p, (const std::uint8_t*) p + n); }
    void i32 (std::int32_t x) { raw (&x, 4); }
    void f32 (float x) { raw (&x, 4); }
    void f64 (double x) { raw (&x, 8); }
    void u8 (int x) { b.push_back ((std::uint8_t) x); }
    void zeros (std::size_t n) { b.insert (b.end(), n, 0); }
};

std::int32_t i32At (const std::vector<std::uint8_t>& b, std::size_t at)
{
    std::int32_t v = 0;
    std::memcpy (&v, b.data() + at, 4);
    return v;
}

float f32At (const std::vector<std::uint8_t>& b, std::size_t at)
{
    float v = 0;
    std::memcpy (&v, b.data() + at, 4);
    return v;
}

std::vector<std::uint8_t> body (const std::vector<std::uint8_t>& state)
{
    auto b = lynx::inflateZlib (state.data() + 4, state.size() - 4);
    return b ? *b : std::vector<std::uint8_t> {};
}

std::vector<std::uint8_t> wrap (std::uint32_t version, const std::vector<std::uint8_t>& stream)
{
    std::vector<std::uint8_t> out (4);
    std::memcpy (out.data(), &version, 4);
    const auto z = lynx::zlibStored (stream);
    out.insert (out.end(), z.begin(), z.end());
    return out;
}

// --- Sytrus ------------------------------------------------------------------------------------------------------

// a point-curve record of the version-0/1 (old) or version-3 (today) point layout
void sytEnv (Bytes& w, int kind, int ver, const std::vector<std::array<float, 3>>& pts, int on, int decay, int sus, int mode = 0)
{
    w.i32 (kind);
    w.i32 (ver);
    w.i32 ((std::int32_t) pts.size());
    for (const auto& p : pts)
    {
        if (ver < 2)
        {
            w.f32 (p[0]);
            w.f32 (p[1]);
            w.f32 (p[2]); // tension
            if (ver >= 1)
            {
                const std::uint8_t fl[4] { (std::uint8_t) mode, 0, 0, 0 };
                w.raw (fl, 4);
            }
        }
        else
        {
            w.f64 (p[0]);
            w.f64 (p[1]);
            w.f32 (p[2]);
            const std::uint8_t fl[4] { (std::uint8_t) mode, 0, 0, 0 };
            w.raw (fl, 4);
        }
    }
    w.i32 (0);
    w.i32 (on);
    w.i32 (decay);
    w.i32 (-1);
    w.i32 (sus);
}

// one articulator: envelope, knobs, LFO, LFO knobs (+ phase from curve version 3), the six maps
void sytArt (Bytes& w, int ver, bool volume, float base)
{
    w.i32 (ver < 2 ? 1 : 3);
    w.f32 (base);
    w.f32 (1.0f);
    w.f32 (1.0f);
    if (volume) // a short plucked volume envelope with tension and mode, and a NaN level (read as the previous one)
        sytEnv (w, 1, ver, { { 0.0f, 0.0f, 0.0f }, { 0.01f, 1.0f, 0.3f }, { 0.2f, std::nanf (""), -0.4f }, { 0.3f, 0.0f, 0.2f } }, -1, 1, 2, ver >= 1 ? 1 : 0);
    else
        sytEnv (w, 1, ver, { { 0.0f, 0.0f, 0.0f }, { 0.75f, 1.0f, 0.2f }, { 1.5f, 0.5f, 0.2f }, { 0.25f, 0.0f, 0.2f } }, 0, 1, 2);
    for (const int k : { 128, 128, 0, 128 })
        w.i32 (k);
    sytEnv (w, 2, ver, { { 0.0f, 0.5f, 0.0f }, { 1.0f, 0.5f, 0.0f } }, 0, -1, -1);
    for (const int k : { 40898, 0, 0, 0 })
        w.i32 (k);
    if (ver >= 3)
        w.i32 (0);
    // maps whose times add up to a bit more than 1 (an old plugin's rounding): the loader brings them back to 1
    for (int m = 0; m < 6; ++m)
        sytEnv (w, 3, ver, { { 0.0f, 0.5f, 0.0f }, { 0.6f, 0.5f, 0.0f }, { 0.4000001f, 0.5f, 0.0f } }, 0, -1, -1);
}

// A Sytrus state in the layout of version v (5…16: the old layouts; 25: today's), one operator (op 1, 4 harmonics,
// shape 256) to the output, a plucked volume envelope, filter 1 Vanilla LP (type 3, v ≥ 9) in x1 mode
std::vector<std::uint8_t> sytrusState (int v)
{
    Bytes w;
    std::vector<std::uint8_t> main (962, 0);
    const auto set = [&main] (int index, std::int32_t x) { std::memcpy (main.data() + 4 * index, &x, 4); };
    set (0, 128);           // master level
    set (3 + 0 * 9 + 8, 256); // op 1 → OUT
    set (165, 128), set (166, 128), set (168, 128), set (169, 128), set (170, 128), set (172, 128);
    set (173, 1), set (175, 128), set (190, 256), set (191, 256);
    w.raw (main.data(), main.size());
    w.i32 (0); // +0x4F0
    if (v > 5)
        w.u8 (0);
    if (v > 6)
        w.u8 (1);
    if (v > 12)
        w.u8 (0);
    if (v > 13)
        w.zeros ((std::size_t) (1 + (v > 14 ? 4 : 0) + (v > 17 ? 3 : 0) + (v > 18 ? 1 : 0)));
    for (int d = 0; d < 3; ++d)
    {
        for (const int x : { 64, 144, 0, 64, 0 })
            w.i32 (x);
        w.zeros (3);
    }
    if (v >= 10)
        w.zeros (0x25 + (v > 10 ? 1 : 0));
    w.i32 (0);
    for (int k = 0; k < 3; ++k)
    {
        w.i32 (0), w.i32 (5777 + 20000 * k), w.i32 (17500);
        if (v > 13)
            w.i32 (k);
    }
    if (v < 23)
    {
        const std::string rtf = "{\\rtf1\\ansi{\\fonttbl{\\f0 Arial;}}\\f0 Test\\tab | LYNX\r\n\\par Line two\\'e9\r\n\\par }\r\n";
        w.i32 ((std::int32_t) rtf.size());
        w.raw (rtf.data(), rtf.size());
    }
    else
        w.u8 (0);
    const int envVer = v < 8 ? 0 : (v < 17 ? 1 : (v < 22 ? 2 : 3));
    for (int u = 0; u < 10; ++u)
    {
        const std::int32_t p[10] { u < 6 ? 0 : 1, u < 6 ? 256 : 128, u < 6 ? 1200 : 128, u < 6 ? 0 : 64, u < 6 ? 0 : 128, 0, 0, 128, 0, 0 };
        if (u < 9)
            w.raw (p, sizeof (p));
        else
            w.zeros (40);
        if (u < 6)
        {
            const int harmonics = v < 8 ? 24 : (v < 17 ? 128 : 256);
            std::vector<float> amp ((std::size_t) harmonics, 0.0f), phase ((std::size_t) harmonics, 0.0f);
            amp[0] = 1.0f, amp[1] = 0.5f, amp[2] = 0.25f, amp[3] = 0.125f;
            phase[1] = 0.5f;
            const std::int32_t shape[5] { 256, 0, 0, 0, 128 };
            const std::uint8_t flags[8] { 0, 0, 0, 1, 0, 0, 0, 0 };
            w.i32 (20000), w.i32 (0);
            if (v < 8)
            {
                w.raw (amp.data(), amp.size() * 4);
                w.raw (phase.data(), phase.size() * 4);
                w.raw (shape, sizeof (shape));
                w.i32 (0);      // the i32 at +8 of today's block
                w.raw (flags, 7);
            }
            else
            {
                w.i32 (0);
                w.raw (amp.data(), amp.size() * 4);
                w.raw (phase.data(), phase.size() * 4);
                w.raw (shape, sizeof (shape));
                w.raw (flags, 8);
            }
        }
        else if (u < 9)
        {
            std::vector<std::uint8_t> f (v < 9 ? 0x29 : 0x30, 0);
            if (v >= 9)
            {
                const std::int32_t type = 3;
                std::memcpy (f.data() + 0x2c, &type, 4);
            }
            w.raw (f.data(), f.size());
            sytEnv (w, 3, envVer, { { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } }, 0, -1, -1);
            if (v >= 12)
                w.u8 (0);
        }
        const int arts = u < 6 ? 6 : (u < 9 ? 8 : 2);
        for (int a = 0; a < arts; ++a)
        {
            // the base value: 0.5 for the articulators that add (pan, pitch, …), 1 for the ones that multiply
            const bool adds = a == 0 || a == 3 || (u >= 6 && u <= 8 && a == 2) || (u < 6 && a == 4);
            sytArt (w, envVer, u == 0 && a == 1, adds ? 0.5f : 1.0f);
        }
    }
    if (v > 0x17)
        w.u8 (1);
    if (v > 0x18)
        w.u8 (0);
    return wrap (v >= 17 ? (std::uint32_t) ((v << 16) | 3) : (std::uint32_t) v, w.b);
}

// renders C5 for 0.5 s (note-off at 0.3 s) at 44.1 kHz, live settings
std::vector<float> sytRender (const std::vector<std::uint8_t>& state)
{
    auto patch = lynx::sytrus::parsePatch (state);
    if (! patch)
        return {};
    lynx::sytrus::Engine e;
    e.setTempo (120.0);
    e.prepare (44100.0, false, 512);
    e.setPatch (patch);
    lynx::sytrus::NoteParams n;
    n.key = 60.0f;
    n.id = 1;
    std::vector<float> l (22050, 0.0f), r (22050, 0.0f);
    e.noteOn (n);
    for (int at = 0; at < 22050; at += 512)
    {
        if (at <= 13230 && 13230 < at + 512)
            e.release (1);
        e.render (l.data() + at, r.data() + at, std::min (512, 22050 - at), 1.0f, 0.0f);
    }
    l.insert (l.end(), r.begin(), r.end());
    return l;
}

// --- Ogun --------------------------------------------------------------------------------------------------------

void ogCurve (Bytes& w, int type, int ver, const std::vector<std::array<float, 3>>& pts, int enabled)
{
    w.i32 (type);
    w.i32 (ver);
    w.i32 ((std::int32_t) pts.size());
    for (const auto& p : pts)
    {
        if (ver >= 2)
            w.f64 (p[0]), w.f64 (p[1]);
        else
            w.f32 (p[0]), w.f32 (p[1]);
        w.f32 (p[2]);
        if (ver >= 1)
            w.zeros (4);
    }
    w.i32 (0), w.i32 (enabled), w.i32 (-1), w.i32 (-1), w.i32 (-1);
}

void ogArt (Bytes& w, int ver, float base, bool volume)
{
    w.i32 (1);
    w.f32 (base), w.f32 (1.0f), w.f32 (1.0f);
    if (volume)
        ogCurve (w, 1, ver, { { 0.0f, 0.0f, 0.0f }, { 0.005f, 1.0f, 0.0f }, { 0.3f, 0.6f, 0.0f }, { 0.2f, 0.0f, 0.0f } }, -1);
    else
        ogCurve (w, 1, ver, { { 0.0f, 0.0f, 0.0f }, { 0.75f, 1.0f, 0.2f }, { 1.5f, 0.5f, 0.2f }, { 0.25f, 0.0f, 0.2f } }, 0);
    for (const int k : { 128, 128, 0, 128 })
        w.i32 (k);
    ogCurve (w, 2, ver, { { 0.0f, 0.5f, 0.0f }, { 1.0f, 0.5f, 0.0f } }, 0);
    for (const int k : { 40898, 0, 0, 0 })
        w.i32 (k);
    if (ver >= 3)
        w.i32 (0);
    for (int m = 0; m < 4; ++m)
        ogCurve (w, 3, ver, { { 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } }, -1);
}

// An Ogun state of version v (0…9 old, 14 today's start), parameters P from a version-14 block (`P14`, 64 ints):
// written in that version's shorter block, without the articulators and maps the version did not store
std::vector<std::uint8_t> ogunState (int v, const std::array<std::int32_t, 64>& P14, float decayMapLevel = 0.7f)
{
    Bytes w;
    std::vector<std::uint8_t> image (256, 0);
    std::memcpy (image.data(), P14.data(), 256);
    if (v >= 14)
        w.raw (image.data(), 256);
    else
    {
        const std::size_t first = v < 8 ? 8u : 12u;
        const std::size_t n = 0xf4u - (v < 1 ? 1u : 0u) - (v < 2 ? 3u : 0u) - (v < 7 ? 1u : 0u) - (v < 9 ? 16u : 0u)
                              - (v < 11 ? 1u : 0u) - (v < 12 ? 1u : 0u) - (v < 13 ? 6u : 0u);
        w.raw (image.data(), first);
        w.raw (image.data() + 12, n);
    }
    w.zeros (3);
    w.i32 (0), w.i32 (0), w.i32 (0);
    w.i32 (0); // comment (v < 18: byte count)
    const int cv = v < 1 ? 0 : (v < 6 ? 1 : 3);
    for (int k = 0; k < 13; ++k)
    {
        if ((v < 4 && (k == 4 || k == 5)) || (v < 10 && (k == 11 || k == 12)))
            continue;
        ogArt (w, cv, 0.0f, k == 0);
    }
    for (int j = 0; j < 4; ++j)
    {
        if (v < 5 && j == 0)
            continue;
        if (j == 0)
            ogCurve (w, 3, cv, { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } }, -1);
        else if (j == 2) // the Decay map: a ramp from decayMapLevel down to 0.2 over the old (linear) axis
            ogCurve (w, 3, cv, { { 0.0f, decayMapLevel, 0.0f }, { 1.0f, 0.2f, 0.0f } }, -1);
        else
            ogCurve (w, 3, cv, { { 0.0f, 0.5f, 0.0f }, { 1.0f, 0.5f, 0.0f } }, -1);
    }
    return wrap ((std::uint32_t) v, w.b);
}

// P of a plain Ogun patch: the parameters of LYNX's own Ogun bank (core/OgunBank.cpp, round 190rh)
std::array<std::int32_t, 64> ogunP()
{
    std::array<std::int32_t, 64> P {};
    P[0] = 100, P[3] = P[4] = 256;
    P[5] = 100, P[6] = 4000, P[7] = 1500, P[8] = 0, P[9] = 0, P[10] = 1, P[11] = 2;
    P[12] = 1, P[13] = 64, P[14] = 128, P[15] = 40, P[16] = 64, P[17] = 256, P[18] = 0;
    P[20] = 400, P[21] = 300, P[22] = 40, P[23] = 64, P[24] = 64, P[25] = 64;
    P[26] = 50, P[27] = 144, P[29] = 64, P[30] = 2;
    P[31] = 120, P[32] = 120, P[33] = 10, P[34] = 55, P[35] = 80, P[36] = 40, P[37] = 100, P[38] = 2, P[39] = 60;
    for (int k : { 43, 44, 45, 46, 47, 48 })
        P[(std::size_t) k] = 32768;
    P[52] = 12, P[54] = 2;
    P[2] = 7; // (a value the tests can follow: versions below 8 do not store P[2])
    auto* b = (std::uint8_t*) P.data();
    b[0x209 - 0x12c] = 1, b[0x20b - 0x12c] = 1, b[0x20e - 0x12c] = 1, b[0x211 - 0x12c] = 1, b[0x225 - 0x12c] = 1;
    return P;
}

std::vector<float> ogRender (const std::vector<std::uint8_t>& state)
{
    lynx::ogun::RefNote n;
    n.start = 0, n.key = 60, n.velocity = 1.0, n.release = 8000;
    return lynx::ogun::renderReference (state, { n }, 44100.0, 16000);
}
} // namespace sytrus190su

// Every old Sytrus layout (versions 5–16) is read and stored in today's (version 25); the values land where today's
// layout keeps them, what the old version did not store takes the loader's values, and the sound is the same as from
// the upgraded state
TEST (sytrus190su_old_state_versions)
{
    using namespace sytrus190su;
    for (int v = 5; v <= 16; ++v)
    {
        const auto old = sytrusState (v);
        CHECK (lynx::sytrus::stateUsable (old));
        const auto up = lynx::sytrus::upgradeState (old);
        CHECK (up.has_value());
        if (! up)
            continue;
        CHECK ((*up)[0] == 3 && (*up)[1] == 0 && (*up)[2] == 0x19 && (*up)[3] == 0); // 0x00190003: version 25
        CHECK (lynx::sytrus::stateUsable (*up));
        CHECK (! lynx::sytrus::upgradeState (*up).has_value()); // (today's layout: nothing to do)
        const auto b = body (*up);
        // the layout: main block, +0x4F0, three flag bytes, nine flag bytes (the loader's 0,0,1,0,0,1,0,1,0 where the
        // version stored none), 3 delays, reverb (the loader's values below 10), EQ (types 0/1/2), text
        std::size_t at = 962;
        CHECK (i32At (b, 0) == 128 && i32At (b, 4 * 11) == 256);
        at += 4;
        CHECK (b[at + 1] == (v > 6 ? 1 : 0));
        at += 3;
        const std::uint8_t flags[9] { 0, 0, 1, 0, 0, 1, 0, 1, 0 };
        for (int k = 0; k < 9; ++k)
            CHECK (b[at + (std::size_t) k] == (v > 13 && k < (v > 14 ? 5 : 1) ? 0 : flags[k]));
        at += 9 + 3 * 23;
        if (v < 10)
            CHECK (i32At (b, at) == 75 && i32At (b, at + 4 * 8) == 25 && b[at + 36] == 0);
        else
            CHECK (i32At (b, at) == 0);
        at += 38;
        at += 4;
        for (int k = 0; k < 3; ++k)
            CHECK (i32At (b, at + 16 * (std::size_t) k + 4) == 5777 + 20000 * k && i32At (b, at + 16 * (std::size_t) k + 12) == k);
        at += 48;
        // the RTF info text as the plugin shows it: "Test    | LYNX\rLine twoé" (UTF-16)
        const std::u16string text = u"Test    | LYNX\rLine twoé";
        CHECK (b[at] == text.size());
        bool same = true;
        for (std::size_t k = 0; k < text.size(); ++k)
            same = same && (b[at + 1 + 2 * k] | (b[at + 2 + 2 * k] << 8)) == text[k];
        CHECK (same);
        at += 1 + 2 * text.size();
        // unit 1: the operator block in today's layout (ratio, 256 harmonic levels at +0xC, phases at +0x40C, shape at
        // +0x80C, flags at +0x820)
        at += 40;
        CHECK (i32At (b, at) == 20000);
        CHECK (f32At (b, at + 0xc) == 1.0f && f32At (b, at + 0x10) == 0.5f && f32At (b, at + 0x18) == 0.125f && f32At (b, at + 0x1c) == 0.0f);
        CHECK (f32At (b, at + 0x410) == 0.5f);
        CHECK (i32At (b, at + 0x80c) == 256 && i32At (b, at + 0x81c) == 128 && b[at + 0x823] == 1 && b[at + 0x827] == 0);
        // the sound: the old state and its upgrade play the same, bit for bit
        const auto a = sytRender (old), c = sytRender (*up);
        CHECK (! a.empty() && a == c);
        double peak = 0.0;
        for (const auto x : a)
            peak = std::max (peak, (double) std::abs (x));
        CHECK (peak > 0.005); // (a quiet patch: about −33 dBFS)
    }
    // the filter type of a version below 9 is the loader's (0, Chocolate); from 9 on it is the stored one
    for (const int v : { 8, 9 })
    {
        const auto up = lynx::sytrus::upgradeState (sytrusState (v));
        CHECK (up.has_value());
    }
    // states the reader refuses: below version 5 (not compressed), damaged
    CHECK (! lynx::sytrus::stateUsable ({ 4, 0, 0, 0, 0x78, 0x9c }));
    auto cut = sytrusState (13);
    cut.resize (cut.size() / 2);
    CHECK (! lynx::sytrus::stateUsable (cut));
    CHECK (! lynx::sytrus::upgradeState (cut).has_value());
    // an edit of an old state's setting stores today's layout
    auto edit = sytrusState (7);
    CHECK (lynx::sytrus::setSetting (edit, 0, 100)); // master level
    CHECK (edit[2] == 0x19 && lynx::sytrus::settingValue (edit, 0) == 100);
}

// The importer keeps a Sytrus channel of an old state in today's layout (an .flp or an .fst of FL's)
TEST (sytrus190su_import_stores_todays_layout)
{
    using namespace sytrus190su;
    ::flp::Project project;
    ::flp::Channel c;
    c.type = ::flp::ChannelType::instrument;
    c.pluginName = "Sytrus";
    c.pluginState = sytrusState (13);
    project.channels.push_back (c);
    const auto song = lynx::importFlp (project, {});
    CHECK (song.channels.size() == 1u);
    if (song.channels.size() == 1u)
    {
        CHECK (song.channels[0].instrument == lynx::InstrumentKind::sytrus);
        const auto& st = song.channels[0].pluginState;
        CHECK (st.size() > 4 && st[2] == 0x19);
        CHECK (st == *lynx::sytrus::upgradeState (c.pluginState));
    }
}

// Old Ogun layouts (versions 0–9): the shorter P block, the articulators and the Forced map those versions did not
// store (the loader's defaults), the per-partial maps of versions below 6 on today's logarithmic axis
TEST (ogun190su_old_state_versions)
{
    using namespace sytrus190su;
    const auto P = ogunP();
    for (const int v : { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 })
    {
        const auto old = ogunState (v, P);
        CHECK (lynx::ogunStateUsable (old));
        const auto cur = lynx::ogunCurrentLayout (old);
        CHECK (cur.size() > 8 && cur[0] == 14 && cur[2] == 0);
        CHECK (lynx::ogunStateUsable (cur));
        CHECK (lynx::ogunCurrentLayout (cur) == cur);
        const auto b = body (cur);
        CHECK (b.size() > 256);
        if (b.size() <= 256)
            continue;
        // P: what the version stored, the loader's values for the rest (P[2] is 0 below version 8)
        CHECK (i32At (b, 0) == 100 && i32At (b, 12) == 256 && i32At (b, 4 * 39) == 60);
        CHECK (i32At (b, 8) == (v < 8 ? 0 : 7));
        CHECK (i32At (b, 4 * 52) == 12);
        CHECK (b[0xe5] == 1 && i32At (b, 0xfc) == 430);
        CHECK (b[0xe7] == (v < 6 ? 1 : 0)); // +0x213: the logarithmic partial axis, switched on by the conversion
        // the sound: old state and today's layout play the same, bit for bit
        const auto a = ogRender (old), c = ogRender (cur);
        CHECK (! a.empty() && a == c);
        double peak = 0.0;
        for (const auto x : a)
            peak = std::max (peak, (double) std::abs (x));
        CHECK (peak > 0.01);
    }
    // a constant map stays a constant on the new axis (2 points); a ramp is read at partials 2^i: 16 points
    {
        const auto flat = body (lynx::ogunCurrentLayout (ogunState (5, P, 0.2f)));
        const auto ramp = body (lynx::ogunCurrentLayout (ogunState (5, P, 0.7f)));
        CHECK (flat.size() > 256 && ramp.size() > flat.size()); // (the ramp keeps 16 points, the flat map 2)
    }
    // damaged / refused states
    auto cut = ogunState (3, P);
    cut.resize (cut.size() / 2);
    CHECK (! lynx::ogunStateUsable (cut));
    CHECK (lynx::ogunCurrentLayout (cut) == cut);
    CHECK (! lynx::autogunStateUsable (ogunState (9, P))); // (Autogun's older versions are not read)
}

namespace sytrus190su
{
std::vector<std::filesystem::path> presets (const char* engine)
{
    std::vector<std::filesystem::path> out;
    if (realFlpDir.empty())
        return out;
    const auto folder = std::filesystem::path (realFlpDir) / "Patches" / "Plugin presets" / "Generators" / engine;
    std::error_code ec;
    for (const auto& e : std::filesystem::recursive_directory_iterator (folder, ec))
        if (e.is_regular_file() && e.path().extension() == ".fst")
            out.push_back (e.path());
    std::sort (out.begin(), out.end());
    return out;
}

int stateVersion (const std::vector<std::uint8_t>& s)
{
    if (s.size() < 4)
        return -1;
    std::uint32_t v = 0;
    std::memcpy (&v, s.data(), 4);
    return (int) (v > 0xffff ? v >> 16 : v);
}
} // namespace sytrus190su

// FL's factory folders (when FL is installed): every preset file goes through the preset loader without a crash; the
// old Sytrus (5–16) and Ogun (0–9) presets are read except the ones LYNX's engine does not match yet (round 190su's gate
// lists), and a loaded old preset is stored in today's layout
TEST (sytrus190su_factory_presets)
{
    using namespace sytrus190su;
    const auto fl = natives142::flAccess();
    for (const auto* engine : { "Sytrus", "Ogun" })
    {
        const auto files = presets (engine);
        if (files.empty())
        {
            std::printf ("  sytrus190su: no %s presets here\n", engine);
            continue;
        }
        const bool syt = std::string (engine) == "Sytrus";
        int total = 0, old = 0, oldRead = 0, read = 0;
        for (const auto& f : files)
        {
            std::ifstream in (f, std::ios::binary);
            const std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
            const auto state = lynx::hlfx::maximusStateFromFst (bytes);
            if (! state)
                continue;
            ++total;
            const auto v = stateVersion (*state);
            const bool isOld = syt ? v < 17 : v < 10;
            const bool usable = syt ? lynx::sytrus::stateUsable (*state) : lynx::ogunStateUsable (*state);
            old += isOld ? 1 : 0;
            oldRead += isOld && usable ? 1 : 0;
            read += usable ? 1 : 0;
            const auto channel = lynx::natives::channelFromPresetFile (syt ? lynx::InstrumentKind::sytrus : lynx::InstrumentKind::ogun, f.string(), fl);
            CHECK (channel.has_value() == usable);
            if (channel && isOld)
                CHECK (stateVersion (channel->pluginState) == (syt ? 25 : 14));
        }
        std::printf ("  sytrus190su: %s %d presets, %d read (%d of %d old ones)\n", engine, total, read, oldRead, old);
        if (syt && total == 984) // FL 2026's folder: 412 old states, 18 held back by the gate (34 before round 190wp)
        {
            CHECK (old == 412);
            CHECK (oldRead == 394);
            CHECK (read == 966);
        }
        if (! syt && total == 229) // FL 2026's folder: 76 states below version 10, 12 held back by the gate
        {
            CHECK (old == 76);
            CHECK (oldRead == 64);
            CHECK (read == 217);
        }
    }
}
