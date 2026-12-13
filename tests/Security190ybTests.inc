// Round 190yb: hostile-input hardening of the file readers (an FL advisory: crafted .flp files ran code in FL). Each
// test feeds the minimal damaged input that a fuzzer or the read-through found and checks it is refused or read safely.

#include "core/LovePhilter.h"
#include "core/Harmor.h"
#include "core/MidiOut.h"
#include "core/Morphine.h"
#include "core/FlmDwSampler.h"
#include "core/FlmImport.h"
#include "core/Ogun.h"

TEST (security190yb_love_philter_mode_out_of_range)
{
    // a unit's mode picks how many filter stages it runs; a mode above FL's 5 wrote past the unit's three stages
    using namespace lynx;
    const auto doc = philter::readDoc (philterState173d3());
    CHECK (doc.has_value());
    if (! doc)
        return;
    for (const int mode : { 5, 6, 100, 0x7fffffff })
    {
        auto d = *doc;
        d.u[0].mode = mode;
        const auto state = philter::parse (philter::writeDoc (d));
        CHECK ((state != nullptr) == (mode <= 5));
        if (state != nullptr)
        {
            philter::Engine engine (state);
            engine.setRate (44100);
            std::vector<float> io (2 * 512, 0.25f);
            engine.render (io.data(), io.data(), 512);
        }
    }
}

TEST (security190yb_patchers_nested_too_deeply)
{
    // a Patcher whose only node is a Patcher whose only node is ... : the import recursed once per level, so a damaged
    // file could run the stack out; past 16 levels the file is refused (real projects nest a few)
    using namespace patcher141;
    const auto nested = [] (int levels) {
        std::vector<std::uint8_t> state;
        for (int k = 0; k < levels; ++k)
        {
            FlBlob blob;
            blob.node (2, 100, k == 0 ? "Fruity Balance" : "Patcher", k == 0 ? std::vector<std::uint8_t> (12, 0) : state,
                       { { 0, 0, 1001, true }, { 0, 0, 1002, false } });
            blob.pin (2001, 0, true, 0, "Audio input");
            blob.pin (2002, 0, false, 0, "Audio output");
            blob.cable (1001, 2001, 1.0f, 0);
            blob.cable (2002, 1002, 1.0f, 0);
            state = blob.finish();
        }
        return state;
    };
    const auto import = [] (const std::vector<std::uint8_t>& state) {
        flp::Project project;
        project.version = "25.2.0.5000";
        project.versionNumber = 25'002'000u;
        project.mixer.resize (2);
        project.mixer[1].index = 1;
        flp::MixerInsert::Slot slot;
        slot.plugin = "Patcher";
        slot.state = state;
        project.mixer[1].slots.push_back (slot);
        lynx::FlpImportOptions options;
        options.fileExists = [] (const std::string&) { return false; };
        (void) lynx::importFlp (project, options);
    };
    bool refused = false;
    try
    {
        import (nested (4));
    }
    catch (const flp::Error&)
    {
        refused = true;
    }
    CHECK (! refused);
    refused = false;
    try
    {
        import (nested (40));
    }
    catch (const flp::Error& e)
    {
        refused = lynx::saferead::isDamaged (e.what());
    }
    CHECK (refused);
    CHECK (lynx::saferead::RecursionGuard::current() == 0);
}

TEST (security190yb_newtone_note_far_past_the_audio)
{
    // a Newtone note ending ~10^12 samples after a one-second take: the render sized its output from it (gigabytes)
    using namespace lynx;
    const auto s = flnewt165::vowel (223.0, 1.0);
    auto t = flnewt165::oneNote ((int) s.frames(), 57.12);
    t.pitches[0].shift = 2.0;
    CHECK (newtonefx::renderEdits (s, t) != nullptr);
    t.pitches[0].curEnd = (std::int64_t) 1e12;
    CHECK (newtonefx::renderEdits (s, t) == nullptr);
}

TEST (security190yb_drumaxx_state_ends_inside_a_parameter)
{
    // a Drumaxx state whose stream stops 3 bytes into a parameter: the reader copied 4 (one past the state)
    std::vector<std::uint8_t> state { 'S', 'S', 'L', 'F' };
    const std::uint32_t size = 4 + 4 * 10 + 3, tag = 0x100000000ull - 0xbbb2accdull; // DMS3
    for (int b = 0; b < 4; ++b)
        state.push_back ((std::uint8_t) (size >> (8 * b)));
    for (int b = 0; b < 4; ++b)
        state.push_back ((std::uint8_t) (tag >> (8 * b)));
    state.resize (8 + size, 0);
    CHECK (! lynx::drumaxxStateUsable (state));
}

TEST (security190yb_live_set_with_more_tracks_than_the_mixer)
{
    // a Live set with more MIDI tracks (each with a clip) than LYNX's 500 inserts: the tracks past the limit had no
    // playlist row, and their clips were written to row −1
    using namespace lynx;
    using als190bq::v;
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12117\" Creator=\"test\">\n<LiveSet><Tracks>";
    for (int k = 0; k < maxMixerTracks + 20; ++k)
        s += "<MidiTrack Id=\"" + std::to_string (10 + k) + "\">" + als175a::name ("T" + std::to_string (k)) + v ("TrackGroupId", "-1")
             + "<DeviceChain><MainSequencer><ClipTimeable><ArrangerAutomation><Events><MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0")
             + v ("CurrentEnd", "4") + "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + als175a::midiNote (0, 0.5, 100) + "</Notes>"
             + v ("MidiKey", "60") + "</KeyTrack></KeyTracks></Notes></MidiClip></Events></ArrangerAutomation></ClipTimeable></MainSequencer>"
             + "</DeviceChain></MidiTrack>";
    s += "</Tracks></LiveSet>\n</Ableton>\n";
    xml::Document doc;
    CHECK (doc.parse (s));
    std::string error;
    const auto song = importAlsXml (doc, als175a::options (nullptr), &error);
    CHECK (song.has_value());
    if (! song)
        return;
    CHECK ((int) song->mixer.size() <= maxMixerTracks);
    for (const auto& clip : song->playlist)
        CHECK (clip.track >= 0 && clip.track < (int) song->playlistTracks.size());
}

TEST (security190yb_json_depth_sees_single_quoted_strings)
{
    // JUCE's JSON parser takes '…' strings: a lone " inside one made the pre-scan read the rest as a string, so a
    // deeply nested .lynx (or plug-in state) reached the recursive parser and ran the stack out
    using lynx::saferead::jsonNestingDepth;
    const auto depth = [] (const std::string& s) { return jsonNestingDepth (s.data(), s.size()); };
    CHECK (depth ("['\"', [[[1]]]]") == 4);
    CHECK (depth ("[\"it's\", [1]]") == 2);
    CHECK (depth ("['a\\'b', {\"k\": [2]}]") == 3);
    std::string deep = "['\"', ";
    for (int k = 0; k < 100000; ++k)
        deep += '[';
    CHECK (depth (deep) == lynx::saferead::maxNesting + 1);
}

TEST (security190yb_sfz_network_paths_and_huge_numbers)
{
    // an SFZ from the internet: its samples and #includes on a network share are not opened (on Windows that sends the
    // user's credentials to the share's host); opcodes far out of range convert defined and the voice plays or ends
    const auto dir = sft::tempDir ("sfz-190yb");
    sfzt::writeSine (dir + "/a440.wav", 440.0, 0.5);
    const auto path = sfzt::writeText (dir + "/x.sfz", R"(#include "//host/share/more.sfz"
<region> sample=a440.wav key=60 pitch_keytrack=1e30 transpose=-3e38 tune=nan
<region> sample=\\host\share\a440.wav key=61
<region> sample=//host/share/a440.wav key=62
)");
    lynx::sfz::Report report;
    std::string error;
    const auto font = lynx::sfz::loadFile (path, &error, &report);
    CHECK (font != nullptr);
    if (font == nullptr)
        return;
    CHECK (font->presets.size() == 1 && font->presets[0].regions.size() == 1);
    sft::Rig rig (path);
    rig.inst->noteOn (60, 0.8f);
    rig.inst->noteOn (72, 0.8f);
    const auto x = rig.run (0.2);
    CHECK (std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); }));
    // fuzzing: a note name's octave of 800000001 overflowed int; such a name is no note
    CHECK (lynx::sfz::noteNumber ("c800000001") == -1 && lynx::sfz::noteNumber ("g#-1837658567") == -1);
    CHECK (lynx::sfz::noteNumber ("c4") == 60 && lynx::sfz::noteNumber ("c1000") == 12012 && lynx::sfz::noteNumber ("c1001") == -1);
}

namespace sec190yb
{
// a factory preset's plugin state from the FL installation the tests were given (empty without one)
std::vector<std::uint8_t> factoryState (const std::string& relative)
{
    if (realFlpDir.empty())
        return {};
    for (const auto& root : { std::filesystem::path (realFlpDir) / "Data" / "Patches", std::filesystem::path (realFlpDir) / "Patches" })
        if (const auto f = root / relative; std::filesystem::exists (f))
        {
            std::ifstream in (f, std::ios::binary);
            const std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
            return lynx::midiout::stateFromFst (bytes);
        }
    return {};
}

// Every 32-bit word of `state` that reads as a small index (−1…15) set to one far past any point list in turn: what an
// envelope's sustain / loop / decay point of a damaged state looks like. `render` must not crash. (Harmor: three of
// its parameter words at 2^30 render non-finite samples, which the mixer's guard silences; noted for the synth round.)
template <typename Render>
int farIndexSweep (const std::vector<std::uint8_t>& state, Render&& render)
{
    int tried = 0, nonFinite = 0;
    for (std::size_t at = 0; at + 4 <= state.size(); at += 4)
    {
        std::int32_t v = 0;
        std::memcpy (&v, state.data() + at, 4);
        if (v < -1 || v > 15)
            continue;
        auto s = state;
        const std::int32_t far = 0x40000000;
        std::memcpy (s.data() + at, &far, 4);
        const auto out = render (s);
        for (const auto x : out)
            if (! std::isfinite (x))
            {
                ++nonFinite;
                break;
            }
        ++tried;
    }
    if (nonFinite > 0)
        std::printf ("  %d of %d far values render non-finite samples\n", nonFinite, tried);
    return tried;
}
} // namespace sec190yb

TEST (security190yb_ogun_and_harmor_envelope_points_past_the_end)
{
    // an envelope's sustain or loop point past its last point indexed the point list out of bounds (Ogun's and Harmor's
    // curve builds); now such a point counts as none
    using namespace lynx;
    const auto og = sec190yb::factoryState ("Plugin presets/Generators/Ogun/Default.fst");
    if (ogunStateUsable (og))
    {
        const std::vector<ogun::RefNote> note { { 0, 60, 0.8, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 384 } };
        CHECK (sec190yb::farIndexSweep (og, [&] (const auto& s) { return ogun::renderReference (s, note, 44100.0, 768); }) > 0);
    }
    const auto hm = sec190yb::factoryState ("Plugin presets/Generators/Harmor/Default.fst");
    if (harmorStateUsable (hm))
    {
        const std::vector<harmor::RefNote> note { { 0, 60, 0.8, 1.0, 0.0, 384 } };
        CHECK (sec190yb::farIndexSweep (hm, [&] (const auto& s) { return harmor::renderReference (s, note, 44100.0, 768); }) > 0);
    }
}

TEST (security190yb_morphine_point_list_that_does_not_fit)
{
    // a morph line / envelope listing 2^31 points of 0 bytes each grew without end (the reader never ran out of data)
    using namespace lynx;
    const auto state = sec190yb::factoryState ("Plugin database/Generators/Synth special/Morphine.fst");
    if (! morphineStateUsable (state))
        return;
    int patched = 0;
    for (const auto* tag : { "0LMM", "0GEM" })
        for (std::size_t at = 0; at + 12 <= state.size(); ++at)
            if (std::memcmp (state.data() + at, tag, 4) == 0)
            {
                auto s = state;
                const std::int32_t cnt = 0x7fffffff, step = 0;
                std::memcpy (s.data() + at + 4, &cnt, 4);
                std::memcpy (s.data() + at + 8, &step, 4);
                CHECK (! morphineStateUsable (s));
                CHECK (morphine::renderReference (s, { { 0, 60 } }, 44100.0, 256, {}).empty());
                ++patched;
                break;
            }
    CHECK (patched > 0);
}

TEST (security190yb_flm_values_out_of_any_range)
{
    // fuzzing, FL Studio Mobile: a drum pad's huge time shift (1e20 or 1e300 beats: finite, so the reader kept it) put a
    // note at INT64_MIN ticks (its length then overflowed), and a DirectWave pitch of inf overflowed int; such a note is
    // not played, such a pitch is 0
    using namespace lynx;
    namespace t = flm190bs;
    const std::vector<float> d (flm::samplepad::defaults, flm::samplepad::defaults + flm::samplepad::count);
    const auto bytes = t::song ({ t::rack (flm::kindMaster, {}),
                                  t::rack (flm::kindNormal, {}, { t::sampleOf ({ "Plain", d }), t::sampleOf ({ "Late", d, false, 1.0e300 }),
                                                                  t::sampleOf ({ "Early", d, false, -1.0e300 }), t::sampleOf ({ "Later", d, false, 1.0e20 }) }),
                                  t::channel (flm::kindMaster, "MASTER", 0, {}),
                                  t::channel (flm::kindNormal, "Kit", 1, { t::lane (3, "Kit", { t::clip (0, 4, 4, 0, 1, { { 0, 0.25, 0 }, { 1, 0.25, 1 }, { 2, 0.25, 2 }, { 3, 0.25, 3 } }) }) }) });
    FlpImportReport report;
    const auto song = importFlm (bytes, t::anyFile (&report));
    CHECK (song.has_value() && song->patterns.size() == 1);
    if (! song || song->patterns.size() != 1)
        return;
    for (const auto& n : song->patterns[0].notes)
        CHECK (n.start >= 0 && n.start < song->patterns[0].lengthTicks && n.length >= 1 && n.start + n.length <= song->patterns[0].lengthTicks);
    CHECK (song->patterns[0].notes.size() == 2); // "Late" and "Later" (pushed past the clip) are not played; "Early" starts at 0

    CHECK (flmdw::pitchSemitones (0.5f) == 0 && flmdw::pitchSemitones (1.0f) == 24 && flmdw::pitchSemitones (0.0f) == -24);
    CHECK (flmdw::pitchSemitones (std::numeric_limits<float>::infinity()) == 0 && flmdw::pitchSemitones (std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK (flmdw::pitchSemitones (1.0e30f) == 1000 && flmdw::pitchSemitones (-1.0e30f) == -1000);
}

TEST (security190yb_flm_bend_ranges_out_of_any_range)
{
    // fuzzing, FL Studio Mobile: GMS's bend range float of 1e22 (× 3, rounded) and Super Saw's knob 37 of 1e30 (× 11)
    // were cast to int out of range; both now saturate at the top of their range (12 semitones)
    using namespace lynx;
    namespace t = flm190bs;
    const auto rackOf = [] (std::uint32_t type, const std::vector<float>& params, const flm182c::Bytes& custom) {
        flm182c::Bytes r;
        flm182c::u32 (r, flm::kindNormal);
        flm182c::tag (r, "10KR");
        flm182c::Bytes rprm;
        for (const float v : { 0.853125f, 0.5f, 0.0f, 0.0f, 0.5f, 0.0f })
            flm182c::f32 (rprm, v);
        return flm182c::chunk ("RACK", flm182c::cat ({ r, flm182c::chunk ("RPRM", rprm), flm190de::moduleWith (type, 2, params, {}, custom) }));
    };
    flm182c::Bytes gmsCustom;
    for (const float v : { 0.0f, 0.0f, 1.0e22f })
        flm182c::f32 (gmsCustom, v);
    auto sawParams = std::vector<float> (40, 0.5f);
    sawParams[37] = 1.0e30f;
    const auto bytes = t::song ({ flm190de::rack (flm::kindMaster, {}), rackOf (flm::module::gmSynth, std::vector<float> (8, 0.5f), gmsCustom),
                                  rackOf (flm::module::superSaw, sawParams, {}),
                                  t::channel (flm::kindMaster, "MASTER", 0, {}),
                                  t::channel (flm::kindNormal, "Gms", 1, { t::lane (0, "Gms", { t::clip (0, 4, 4, 0, 1, { { 0, 1, 60 } }) }) }),
                                  t::channel (flm::kindNormal, "Saw", 2, { t::lane (0, "Saw", { t::clip (0, 4, 4, 0, 1, { { 0, 1, 60 } }) }) }) });
    FlpImportReport report;
    const auto song = importFlm (bytes, t::anyFile (&report));
    CHECK (song.has_value());
    if (! song)
        return;
    const auto* gms = flm182c::channelNamed (*song, "Gms");
    const auto* saw = flm182c::channelNamed (*song, "Saw");
    CHECK (gms != nullptr && saw != nullptr);
    if (gms != nullptr)
        CHECK (gms->misc.pitchRange == 12);
    if (saw != nullptr)
        CHECK (saw->misc.pitchRange == 12);
}
