// Round 190wp (0.1.35 fix batch 3, from the W1 audit's sound gaps): FLAC samples in the tools, Maximus' other curve
// shapes, old FL installs' pack samples (Wave Traveller's factory presets). FL's multi-out FPC kits as one FPC channel:
// tests/Fpc190qTests.inc. Included from tests.cpp (after Maximus168xTests.inc: mx168Slot).

#include <filesystem>
#include <fstream>

#include "../tools/WavReader.h"
#include "core/FlPluginDb.h"
#include "core/MaximusFx.h"

namespace
{
// a 64-sample FLAC (mono, 16-bit, 22.05 kHz: 12000 · sin (0.3 i)), metadata = STREAMINFO only
const std::uint8_t wp190Flac[] = {
    0x66, 0x4c, 0x61, 0x43, 0x80, 0x00, 0x00, 0x22, 0x02, 0x40, 0x02, 0x40, 0x00, 0x00, 0x60, 0x00, 0x00, 0x60, 0x05, 0x62,
    0x20, 0xf0, 0x00, 0x00, 0x00, 0x40, 0x08, 0x6c, 0x04, 0x1b, 0xbf, 0x26, 0xdc, 0xfb, 0xe2, 0x69, 0xf8, 0x56, 0xe7, 0x8e,
    0x53, 0x32, 0xff, 0xf8, 0x66, 0x08, 0x00, 0x3f, 0x72, 0x16, 0x00, 0x00, 0x0d, 0xda, 0x1a, 0x77, 0x0a, 0x09, 0xfb, 0xa6,
    0xa0, 0xe1, 0xe5, 0xdf, 0x06, 0x48, 0x8a, 0x16, 0x82, 0xf4, 0x5a, 0x08, 0x73, 0x0d, 0x1e, 0x89, 0x26, 0x55, 0x45, 0x76,
    0xca, 0x59, 0x71, 0x2f, 0x64, 0xed, 0xcf, 0x4b, 0xf0, 0xb4, 0x0f, 0xa3, 0x3c, 0x46, 0x20, 0xb6, 0x17, 0xa2, 0xc8, 0x41,
    0x98, 0x2e, 0xd4, 0x73, 0x42, 0xa7, 0xbc, 0x65, 0x2c, 0xbb, 0x97, 0x72, 0x6a, 0xe3, 0xa5, 0x71, 0x75, 0xa4, 0x20, 0x4d,
    0x01, 0x24, 0x2d, 0x06, 0x00, 0xaf, 0x10, 0x05, 0xe3, 0xa1, 0x12, 0xd5, 0xab, 0x2f, 0x49, 0x4f, 0xae, 0xf5,
};

// the RMS of a quiet sine after a Maximus slot of revision `rev` (the last second of two)
double wp190MaximusRms (const std::vector<std::uint8_t>& slot, int rev)
{
    auto fx = lynx::maximusfx::make (slot, rev);
    fx->prepare (44100.0);
    std::vector<float> l (88200), r (88200);
    for (std::size_t i = 0; i < l.size(); ++i)
        l[i] = r[i] = 0.05f * (float) std::sin (2.0 * 3.141592653589793 * 220.0 * (double) i / 44100.0);
    lynx::EffectParams params {};
    for (std::size_t at = 0; at < l.size(); at += 512)
        fx->process (l.data() + at, r.data() + at, (int) std::min<std::size_t> (512, l.size() - at), params, 120.0);
    double sum = 0.0;
    for (std::size_t i = 44100; i < l.size(); ++i)
        sum += (double) l[i] * l[i];
    return std::sqrt (sum / 44100.0);
}
} // namespace

TEST (bugs190wp_flac_samples_decode_in_the_tools)
{
    // W1 A-FPC: FL's Jayce Lewis kits (.flac samples) rendered silent in renderwav, whose reader had no FLAC
    using namespace lynx;
    CHECK (tools::looksLikeFlac (wp190Flac, sizeof (wp190Flac)) && ! tools::looksLikeFlac (wp190Flac + 1, sizeof (wp190Flac) - 1));
    const auto file = std::filesystem::temp_directory_path() / "lynx-190wp-test.flac";
    {
        std::ofstream out (file, std::ios::binary);
        out.write (reinterpret_cast<const char*> (wp190Flac), (std::streamsize) sizeof (wp190Flac));
    }
    const auto sample = tools::readWav (file.string());
    std::error_code error;
    std::filesystem::remove (file, error);
    CHECK (sample != nullptr);
    if (sample == nullptr)
        return;
    CHECK (sample->sampleRate == 22050.0 && sample->frames() == 64 && ! sample->isStereo());
    int exact = 0;
    for (std::size_t i = 0; i < 64; ++i)
        exact += sample->left[i] == (float) (int) (12000.0 * std::sin ((double) i * 0.3)) / 32768.0f ? 1 : 0;
    CHECK (exact == 64);
    // not FLAC: refused
    std::vector<std::vector<float>> channels;
    double rate = 0.0;
    CHECK (! tools::decodeFlac (wp190Flac + 4, sizeof (wp190Flac) - 4, channels, rate));
}

TEST (bugs190wp_maximus_plays_every_curve_shape_from_revision_4)
{
    // W1 B-Maximus: FL's "Destruction" (a Double curve segment) and "Nawak" (Hold) were refused, so the slot played dry or
    // the import fell back to the Limiter. Revision 4 plays them (fxbank: Destruction −61 dB, Nawak −84 dB from FL);
    // a slot saved before keeps its revision and plays as it did.
    using namespace lynx;
    CHECK (makeEffectSlot (EffectKind::maximus).engineRev >= 4);
    const auto slot = mx168Slot();
    const auto plain = wp190MaximusRms (slot, 4);
    CHECK (std::abs (wp190MaximusRms (slot, 3) - plain) < 1e-9); // (the usual shapes: the revisions agree)
    for (const std::uint8_t type : { (std::uint8_t) 1, (std::uint8_t) 2 })
    {
        auto pts = maximusfx::curveForEditing (slot, 3);
        CHECK (pts.size() == 3);
        if (pts.size() != 3)
            continue;
        pts[1].type = type;
        pts[1].tension = 0.5f;
        const auto edited = maximusfx::withCurve (slot, 3, pts);
        const auto blob = maximusfx::unpack (edited);
        CHECK (blob.has_value());
        if (! blob)
            continue;
        CHECK (maximusfx::presetOf (*blob, false) == nullptr && maximusfx::presetOf (*blob, true) != nullptr);
        CHECK (hlfx::makeMaximusPreset (blob->state) == nullptr); // (the other engines' callers: unchanged)
        const auto old = wp190MaximusRms (edited, 3), now = wp190MaximusRms (edited, 4);
        CHECK (std::abs (old - 0.05 / std::sqrt (2.0)) < 1e-4); // revision 3: dry, as before
        CHECK (std::isfinite (now) && std::abs (now - plain) > 1e-4 && std::abs (now - old) > 1e-4); // revision 4: the curve acts
        if (type == 2)
            CHECK (now < old * 0.5); // Hold: the segment keeps its start (0) up to the point: a quiet sine is pushed down
    }
}

TEST (bugs190wp_old_fl_install_pack_samples_are_found_in_legacy_packs)
{
    // W1 A-WaveTraveller: FL's factory Wave Traveller presets name FL 4's pack folders; FL 2026 keeps those packs under
    // Packs\Legacy\ (drums under Legacy\Drums\). FL finds them by name; LYNX now looks there (presetbank 0 → 7.6).
    using namespace lynx;
    FlPathRoots roots;
    roots.factoryData = "C:\\Program Files\\Image-Line\\FL Studio 2026";
    std::vector<std::string> asked;
    const auto drums = [&asked] (const std::string& p) {
        asked.push_back (p);
        return p == "C:\\Program Files\\Image-Line\\FL Studio 2026\\Data\\Patches\\Packs\\Legacy\\Drums\\HipHop\\HIP_Kick_3.wav";
    };
    CHECK (locateFlSample ("D:\\Program Files\\FLStudio4\\Data\\Patches\\Packs\\HipHop\\HIP_Kick_3.wav", roots, {}, drums)
           == "C:\\Program Files\\Image-Line\\FL Studio 2026\\Data\\Patches\\Packs\\Legacy\\Drums\\HipHop\\HIP_Kick_3.wav");
    const auto vocals = [] (const std::string& p) {
        return p == "C:\\Program Files\\Image-Line\\FL Studio 2026\\Data\\Patches\\Packs\\Legacy\\Vocals\\VOC_Go.wav";
    };
    CHECK (locateFlSample ("D:\\Program Files\\FLStudio4 PE\\Data\\Patches\\Packs\\Vocals\\VOC_Go.wav", roots, {}, vocals)
           == "C:\\Program Files\\Image-Line\\FL Studio 2026\\Data\\Patches\\Packs\\Legacy\\Vocals\\VOC_Go.wav");
    // a pack path of this FL itself is still found where it is
    const auto here = [] (const std::string& p) { return p == "C:\\Program Files\\Image-Line\\FL Studio 2026\\Data\\Patches\\Packs\\Loops\\DL Breaker.wav"; };
    CHECK (locateFlSample ("%FLStudioFactoryData%\\Data\\Patches\\Packs\\Loops\\DL Breaker.wav", roots, {}, here)
           == "C:\\Program Files\\Image-Line\\FL Studio 2026\\Data\\Patches\\Packs\\Loops\\DL Breaker.wav");
    // nothing there: not found (no other folder is made up)
    CHECK (locateFlSample ("D:\\Program Files\\FLStudio4\\Data\\Patches\\Packs\\HipHop\\Nope.wav", roots, {}, [] (const std::string&) { return false; }).empty());
}

TEST (bugs190wp_ara_clips_keep_their_gain_and_fades)
{
    // 190wj's ARA matrix (GAP-ARA-05 / 06): a clip edited in Melodyne ignored its gain (−6 dB) and its fades. The host
    // now puts them on what the plugin plays, at the timeline's seconds (core/AraRegions.h ClipLevels)
    using namespace lynx;
    auto s = ara190kx::songWithClips(); // (120 BPM: 1920 ticks = 1 s)
    s.playlist[0].gain = 0.5f;                // clip 1: 0…1 s, −6 dB
    s.playlist[1].fadeIn = 480;               // clip 2: 2…2.5 s, a 0.25 s fade in, straight
    s.playlist[1].linearFades = 1;
    const auto levels = ara::clipLevelsOf (s, ara::regionsOf (s, 0));
    CHECK (levels.any && levels.clips.size() == 3);
    CHECK (std::abs (levels.at (0.5) - 0.5f) < 1e-6f);
    CHECK (std::abs (levels.at (2.0)) < 1e-6f && std::abs (levels.at (2.125) - 0.5f) < 1e-4f && std::abs (levels.at (2.3) - 1.0f) < 1e-6f);
    CHECK (levels.at (1.5) == 1.0f && levels.at (20.0) == 1.0f); // (between and after the clips: what the plugin plays)
    // nothing to do when no clip has a gain or a fade
    auto plain = ara190kx::songWithClips();
    CHECK (! ara::clipLevelsOf (plain, ara::regionsOf (plain, 0)).any);
    // GAP-ARA-07: a channel whose only clip is muted has no region (the host binds no instance for it)
    plain.playlist[0].muted = plain.playlist[1].muted = plain.playlist[4].muted = true;
    CHECK (ara::regionsOf (plain, 0).empty());
}

// round 190wp, from the sub-round on Transporter / Vocodex / BeepMap (sub-fx/FINDINGS.md)
TEST (tp190wp_flush_when_playback_starts)
{
    using namespace lynx;
    // FL flushes the plug-in at the start of playback: the fade falls from 1 (k = exp(-30pi/fs)), the loops are cleared
    // once it is below 1e-7 (7542 samples at 44.1 kHz, at the next 512-frame call) and it fades back in (REA_rodada167f 3.1)
    auto run = [] (int rev, bool stoppedFirst) {
        auto slot = makeEffectSlot (EffectKind::flTransporter); // Default preset: dry 0 dB, loops 0 dB, Auto
        slot.engineRev = rev;
        auto fx = makeEffect (slot);
        fx->prepare (44100.0);
        std::vector<float> out;
        int t = 0;
        auto block = [&] (bool playing) {
            std::vector<float> l (512), r (512);
            for (int i = 0; i < 512; ++i, ++t)
                l[(size_t) i] = r[(size_t) i] = 0.25f * (float) std::sin (2.0 * 3.14159265358979 * 220.0 * t / 44100.0);
            fx->setPlaying (playing);
            fx->process (l.data(), r.data(), 512, slot.params, 120.0);
            out.insert (out.end(), l.begin(), l.end());
        };
        if (stoppedFirst)
            for (int b = 0; b < 40; ++b) block (false); // the mixer runs while stopped: the fade opens
        const auto edge = out.size();
        for (int b = 0; b < 40; ++b) block (true);
        return std::make_pair (out, edge);
    };
    auto rms = [] (const std::vector<float>& x, size_t a, size_t b) {
        double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) (b - a)); };
    for (bool stoppedFirst : { true, false }) // live play after a stop; an export (fresh effect, playing from block 0)
    {
        const auto [o, e] = run (5, stoppedFirst);
        CHECK (rms (o, e + 2500, e + 7600) < 1.0e-5);           // flushed: silent (fade^2 < 3e-5)
        CHECK (rms (o, e + 9500, e + 15000) > 0.15);            // back at the dry level (0.25/sqrt2 = 0.177)
    }
    const auto [old, e0] = run (4, true);                        // a project saved before: plays through
    CHECK (rms (old, e0 + 2500, e0 + 7600) > 0.15);
}

TEST (vocodex190wp_old_state_versions_load_like_fl)
{
    using namespace lynx;
    // a version-2 state by hand: 13 maps of 2 points, 19 controls, the 0x20-byte block, no option bytes, tone "", 1 note
    auto put = [] (std::vector<std::uint8_t>& v, const void* p, size_t n) { auto b = (const std::uint8_t*) p; v.insert (v.end(), b, b + n); };
    auto i32 = [&] (std::vector<std::uint8_t>& v, std::int32_t x) { put (v, &x, 4); };
    auto make = [&] (int version) {
        std::vector<std::uint8_t> d;
        i32 (d, version);
        for (int m = 0; m < 13; ++m)
        {
            i32 (d, 3), i32 (d, 0), i32 (d, 2);
            for (double x : { 0.0, 1.0 }) { double y = 0.5; float t = 0; std::uint32_t f = 0; put (d, &x, 8); put (d, &y, 8); put (d, &t, 4); put (d, &f, 4); }
            d.insert (d.end(), 20, 0);
        }
        for (int k = 0; k < (version == 2 ? 19 : 20); ++k) i32 (d, 1000 + k);
        for (std::int32_t x : { 1, 2, 0, 47, 0, 0, 1 }) i32 (d, x);     // RMS, order 2, unison 0, 47 bands, draft, ModIn 0, CarIn 1
        for (std::uint8_t b : { 0, 1, 0, 1 }) d.push_back (b);          // L-R, MIN TIMES, TO MOD, THREADED
        d.push_back (0); i32 (d, 1); i32 (d, 60);                       // tone "", notes {60}
        return d;
    };
    CHECK (! vocodex::parseState (make (2)));                            // the raw old layout is not version 5
    const auto up2 = vocodex::upgradeState (make (2));
    const auto s2 = vocodex::parseState (up2);
    CHECK (s2 && s2->version == 5 && up2.size() == make (2).size() + 4 + 4 + 13);
    CHECK (s2->params[vocodex::carNoiseHp] == 58000);                    // FL's value for the control v2 lacks
    CHECK (s2->params[vocodex::carNoise] == 1006 && s2->params[vocodex::hold] == 1007 && s2->params[vocodex::unisonPan] == 1018);
    CHECK (s2->holdMode == 1 && s2->bands == 47 && s2->carIn == 1 && s2->minTimes && s2->threaded && ! s2->toMod);
    CHECK (s2->subtractiveGate && ! s2->toNoise && ! s2->fromCar && ! s2->fromConsonants);
    CHECK (s2->mapAxis[3] == 1 && s2->mapAxis[4] == 1 && s2->mapAxis[0] == 0);
    CHECK (s2->notes == std::vector<int> { 60 });
    const auto s3 = vocodex::parseState (vocodex::upgradeState (make (3)));
    CHECK (s3 && s3->params[vocodex::carNoiseHp] == 1007 && s3->params[vocodex::unisonPan] == 1019);
    auto v1 = make (2); v1[0] = 1;
    CHECK (vocodex::upgradeState (v1) == v1 && ! vocodexEffect (v1));   // older than FL accepts: unchanged, refused
    auto trailing = make (2); trailing.push_back (0);
    CHECK (vocodex::upgradeState (trailing) == trailing);                // a layout that does not end exactly: untouched
    const auto conv = vocodexEffect (make (2));                         // the import keeps the slot (it was dropped)
    CHECK (conv && vocodex::parseState (conv->slot.state) && conv->slot.state[0] == 5);
}

TEST (beepmap190wp_16bit_bitmaps_read_as_fl)
{
    using namespace lynx;
    // version-0 state: 15 settings (Frequency 4800, Length 2048, Scale 0, Loop 1, Max height 16), then a 4x3 BI_RGB 16-bit BMP
    auto le = [] (std::vector<std::uint8_t>& v, std::uint32_t x, int n) { for (int k = 0; k < n; ++k) v.push_back ((std::uint8_t) (x >> 8 * k)); };
    std::vector<std::uint8_t> bmp { 'B', 'M' };
    const int w = 4, h = 3, stride = 8;
    le (bmp, 54 + stride * h, 4); le (bmp, 0, 4); le (bmp, 54, 4);
    le (bmp, 40, 4); le (bmp, w, 4); le (bmp, h, 4); le (bmp, 1, 2); le (bmp, 16, 2); le (bmp, 0, 4);
    le (bmp, stride * h, 4); le (bmp, 0, 4); le (bmp, 0, 4); le (bmp, 0, 4); le (bmp, 0, 4);
    for (int i = 0; i < w * h; ++i) le (bmp, 0x7FFF, 2);                // white in X1R5G5B5
    std::vector<std::uint8_t> state;
    le (state, 0, 4);
    for (int k = 0; k < 15; ++k) le (state, k == 0 ? 4800 : k == 1 ? 2048 : k == 5 ? 1 : k == 14 ? 16 : 0, 4);
    le (state, (std::uint32_t) bmp.size(), 4);
    state.insert (state.end(), bmp.begin(), bmp.end());
    CHECK (beepMapStateUsable (state));                                 // was refused (24/32 bpp only)
    const auto pic = beepMapPicture (state);
    CHECK (pic && pic->width == 4 && pic->height == 3);
    CHECK (pic->bgr[0] == 0xFF && pic->bgr[1] == 0x7F && pic->bgr[2] == 0); // FL: blue = low byte, green = high byte, red 0
    beepmap::RefNote n;
    const auto out = beepmap::renderReference (state, { n }, 44100.0, 8192);
    double l = 0, r = 0;
    for (size_t i = 0; i + 1 < out.size(); i += 2) l += std::fabs (out[i]), r += std::fabs (out[i + 1]);
    CHECK (l == 0.0 && r > 0.0);                                         // red (left) silent, as in FL's renders of duda1..6
}

// round 190wp, from the Sytrus sub-round (sub-sytrus/test-proposal.inc): FLAT on a Chocolate filter whose cutoff moves
namespace sytrus190su
{
// round 190wp: a Sytrus state of today's layout (25) — op 1 (4 harmonics, shape 256, no envelope) into
// filter 1, filter 1 to the output; filter 1 = Chocolate (type 0) in mode `mode`, cutoff 40, cutoff
// envelope depth 253 and an enabled cutoff envelope that falls from the top to the cutoff knob over 0.25 s; its FLAT byte = `flat`
std::vector<std::uint8_t> flatChocolateState (bool flat, int mode)
{
    Bytes w;
    std::vector<std::uint8_t> main (962, 0);
    const auto set = [&main] (int index, std::int32_t x) { std::memcpy (main.data() + 4 * index, &x, 4); };
    set (0, 128);
    set (3 + 6 * 9 + 0, 256); // op 1 → filter 1
    set (3 + 6 * 9 + 8, 256); // filter 1 → OUT
    set (165, 128), set (166, 128), set (168, 128), set (169, 128), set (170, 128), set (172, 128);
    set (173, 1), set (175, 128), set (190, 256), set (191, 256);
    w.raw (main.data(), main.size());
    w.i32 (0);
    w.u8 (0), w.u8 (1), w.u8 (0);
    w.zeros (9);
    for (int d = 0; d < 3; ++d)
    {
        for (const int x : { 64, 144, 0, 64, 0 })
            w.i32 (x);
        w.zeros (3);
    }
    w.zeros (0x26);
    w.i32 (0);
    for (int k = 0; k < 3; ++k)
        w.i32 (0), w.i32 (5777 + 20000 * k), w.i32 (17500), w.i32 (k);
    w.u8 (0);
    for (int u = 0; u < 10; ++u)
    {
        std::int32_t p[10] { u < 6 ? 0 : 1, u < 6 ? 256 : 128, u < 6 ? 1200 : 128, u < 6 ? 0 : 64, u < 6 ? 0 : 128, 0, 0, 128, 0, 0 };
        if (u == 6)
        {
            const std::int32_t f1[10] { mode, 253, 40, 0, 128, 128, 0, 128, 128, 0 };
            std::memcpy (p, f1, sizeof (p));
        }
        if (u < 9)
            w.raw (p, sizeof (p));
        else
            w.zeros (40);
        if (u < 6)
        {
            std::vector<float> amp (256, 0.0f), phase (256, 0.0f);
            amp[0] = 1.0f, amp[1] = 0.5f, amp[2] = 0.25f, amp[3] = 0.125f;
            phase[1] = 0.5f;
            const std::int32_t shape[5] { 256, 0, 0, 0, 128 };
            const std::uint8_t flags[8] {};
            w.i32 (20000), w.i32 (0), w.i32 (0);
            w.raw (amp.data(), amp.size() * 4);
            w.raw (phase.data(), phase.size() * 4);
            w.raw (shape, sizeof (shape));
            w.raw (flags, 8);
        }
        else if (u < 9)
        {
            std::vector<std::uint8_t> f (0x30, 0);
            const std::int32_t type = u == 6 ? 0 : 3;
            std::memcpy (f.data() + 0x2c, &type, 4);
            f[1] = (std::uint8_t) (u == 6 && flat ? 1 : 0);
            w.raw (f.data(), f.size());
            sytEnv (w, 3, 3, { { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } }, 0, -1, -1);
            w.u8 (0);
        }
        const int arts = u < 6 ? 6 : (u < 9 ? 8 : 2);
        for (int a = 0; a < arts; ++a)
        {
            const bool adds = a == 0 || a == 3 || (u >= 6 && u <= 8 && a == 2) || (u < 6 && a == 4);
            // every articulator at rest (maps flat at the neutral level: 0.5 where it adds, 1 where it multiplies) except
            // filter 1's cutoff (adds): its envelope on, from the top down to the knob's value in 0.25 s, then held
            const auto rest = adds ? 0.5f : 1.0f;
            const bool cut = u == 6 && a == 2;
            w.i32 (3), w.f32 (rest), w.f32 (1.0f), w.f32 (1.0f);
            if (cut)
                sytEnv (w, 1, 3, { { 0.0f, 1.0f, 0.0f }, { 0.05f, 1.0f, 0.0f }, { 0.25f, 0.5f, 0.0f }, { 0.1f, 0.5f, 0.0f } }, -1, -1, 2);
            else
                sytEnv (w, 1, 3, { { 0.0f, rest, 0.0f }, { 1.0f, rest, 0.0f } }, 0, -1, -1);
            for (const int k : { 128, 128, 0, 128 })
                w.i32 (k);
            sytEnv (w, 2, 3, { { 0.0f, 0.5f, 0.0f }, { 1.0f, 0.5f, 0.0f } }, 0, -1, -1);
            for (const int k : { 40898, 0, 0, 0, 0 })
                w.i32 (k);
            for (int m = 0; m < 6; ++m)
                sytEnv (w, 3, 3, { { 0.0f, rest, 0.0f }, { 1.0f, rest, 0.0f } }, 0, -1, -1);
        }
    }
    w.u8 (1);
    w.u8 (0);
    return wrap ((25u << 16) | 3u, w.b);
}

double leftRmsDb (const std::vector<float>& lr) // sytRender's output: left 22 050 samples, then right
{
    double s = 0.0;
    for (std::size_t i = 0; i < 22050 && i < lr.size(); ++i)
        s += (double) lr[i] * lr[i];
    return 10.0 * std::log10 (s / 22050.0 + 1e-300);
}
} // namespace sytrus190su

TEST (sytrus190wp_flat_chocolate_moving_cutoff)
{
    using namespace sytrus190su;
    struct Case { bool flat; int mode; double dll; };
    // FL's DLL: rms of the left channel, dBFS (FLAT off: LYNX was already there; FLAT on: LYNX was −14.638 / −10.108)
    for (const Case c : { Case { false, 1, -13.6618 }, Case { false, 5, -9.1693 }, Case { true, 1, -16.8735 }, Case { true, 5, -16.7376 } })
    {
        const auto out = sytRender (flatChocolateState (c.flat, c.mode));
        CHECK (out.size() == 44100);
        CHECK (std::abs (leftRmsDb (out) - c.dll) < 0.01);
    }
    // FLAT changes the sound of a moving Chocolate filter (before the fix the ramped kernel ignored it: ~1 dB apart)
    CHECK (leftRmsDb (sytRender (flatChocolateState (false, 1))) - leftRmsDb (sytRender (flatChocolateState (true, 1))) > 3.0);
    // a channel saved before revision 15 (round 190wp's 7, moved at rollup 190yj) keeps the old ramped kernel (Engine::setFlatRamp (false): LYNX's level before)
    auto patch = lynx::sytrus::parsePatch (flatChocolateState (true, 1));
    CHECK (patch != nullptr);
    if (patch != nullptr)
    {
        lynx::sytrus::Engine e;
        e.setFlatRamp (false);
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
        CHECK (std::abs (leftRmsDb (l) - (-14.638)) < 0.05);
    }
}
