#include "core/FruitySlicer2.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

#include "core/Song.h"

namespace lynx::fslicer2
{
namespace
{
struct Reader
{
    const std::vector<std::uint8_t>& b;
    std::size_t p = 0;
    bool ok = true;

    bool need (std::size_t n)
    {
        if (! ok || p + n > b.size())
            ok = false;
        return ok;
    }
    template <typename T>
    T get()
    {
        T v {};
        if (need (sizeof (T)))
        {
            std::memcpy (&v, b.data() + p, sizeof (T));
            p += sizeof (T);
        }
        return v;
    }
    std::int32_t i32() { return get<std::int32_t>(); }
    std::uint32_t u32() { return get<std::uint32_t>(); }
    std::uint64_t u64() { return get<std::uint64_t>(); }
    float f32() { return get<float>(); }
    std::uint8_t u8() { return get<std::uint8_t>(); }
    // a u32 byte count (the closing NUL counted), then the bytes
    std::string str()
    {
        const auto n = u32();
        if (n > (1u << 20) || ! need (n))
        {
            ok = false;
            return {};
        }
        std::string s (reinterpret_cast<const char*> (b.data() + p), n);
        p += n;
        while (! s.empty() && s.back() == '\0')
            s.pop_back();
        return s;
    }
};
} // namespace

std::optional<State> parse (const std::vector<std::uint8_t>& bytes)
{
    // FL's wrapper header (u32 1, u32 1, u64, u32 0, u64 size), then the plugin's own (u32 1, 8, 0), then "slc1"
    std::size_t at = std::string::npos;
    for (std::size_t i = 0; i + 4 <= bytes.size() && i < 64; ++i)
        if (bytes[i] == 's' && bytes[i + 1] == 'l' && bytes[i + 2] == 'c' && bytes[i + 3] == '1')
        {
            at = i;
            break;
        }
    if (at == std::string::npos)
        return std::nullopt;
    Reader r { bytes, at + 4 };
    State s;
    s.version = r.i32();
    if (! r.ok || s.version < 1 || s.version > 4)
        return std::nullopt;
    s.trackCount = r.i32();
    s.embedAudio = r.i32();
    r.i32();  // auto-slice mode
    r.i32();  // grid slice count
    r.f32();  // auto-slice sensitivity
    r.u8();   // "slice at 0"
    r.f32();  // load option
    s.rootNote = r.i32();
    if (! r.ok || s.trackCount < 1 || s.trackCount > 64)
        return std::nullopt;
    for (int t = 0; t < s.trackCount && r.ok; ++t)
    {
        State track;
        track.output = r.i32();
        track.volume = r.f32();
        track.pan = r.f32();
        track.semitones = r.i32();
        track.cents = r.f32();
        track.timeMode = r.i32();
        track.monophonic = r.u8() != 0;
        track.filterType = r.i32();
        track.cutoff = r.f32();
        track.resonance = r.f32();
        r.i32(); // (unknown)
        // the sample block
        r.i32(); // (unknown)
        track.path = r.str();
        const auto count = r.i32();
        if (! r.ok || count < 0 || count > 128)
            return std::nullopt;
        track.sampleBpm = r.f32();
        track.chromaticSlice = r.i32();
        r.f32(); // (the load option at load time)
        if (r.i32() == 1) // the audio itself: frames, channels, rate, then planar floats
        {
            const auto frames = r.i32(), channels = r.i32(), rate = r.i32();
            if (! r.ok || frames < 0 || channels < 0 || channels > 8 || (std::int64_t) frames * channels > (std::int64_t) 1 << 30)
                return std::nullopt;
            track.embeddedRate = rate;
            if (frames > 0)
                for (int c = 0; c < channels && r.ok; ++c)
                {
                    if (! r.need ((std::size_t) frames * 4))
                        return std::nullopt;
                    std::vector<float> ch ((std::size_t) frames);
                    std::memcpy (ch.data(), bytes.data() + r.p, (std::size_t) frames * 4);
                    r.p += (std::size_t) frames * 4;
                    track.embedded.push_back (std::move (ch));
                }
        }
        for (int i = 0; i < count && r.ok; ++i)
        {
            Slice c;
            c.output = r.i32();
            c.key = r.i32();
            c.start = r.i32();
            c.end = r.i32();
            c.gain = r.f32();
            c.pan = r.f32();
            c.transpose = r.i32();
            c.detune = r.f32();
            c.playMode = r.u8();
            c.fadeOutSeconds = r.f32();
            c.filterType = r.i32();
            c.cutoff = r.f32();
            c.resonance = r.f32();
            c.attack = r.f32();
            c.hold = r.f32();
            c.decay = r.f32();
            c.sustain = r.f32();
            c.release = r.f32();
            if (s.version > 2)
                c.name = r.str();
            track.slices.push_back (std::move (c));
        }
        if (s.version > 3)
            r.i32(); // (a GUI value)
        if (! r.ok)
            return std::nullopt;
        if (t == 0) // (FL keeps the first track only)
        {
            track.version = s.version;
            track.trackCount = s.trackCount;
            track.embedAudio = s.embedAudio;
            track.rootNote = s.rootNote;
            s = std::move (track);
        }
    }
    if (! r.ok)
        return std::nullopt;
    return s;
}

int sliceKey (const State& s, int index)
{
    if (index < 0 || index >= (int) s.slices.size())
        return -1;
    const auto k = s.slices[(std::size_t) index].key;
    return k >= 0 ? k : s.rootNote + index;
}

fslicer::State toFruitySlicer (const State& s, const std::string& path, std::int64_t frames, int sampleRate)
{
    auto out = fslicer::fresh (path, sampleRate > 0 ? sampleRate : 44100);
    out.declick = 0; // (Slicer 2 has no declick switch: its slices end with their own fade-out)
    out.bpm = s.sampleBpm > 0.0f ? s.sampleBpm : 120.0f;
    if (frames > 0 && sampleRate > 0)
        out.lengthBeats = (float) ((double) frames / (double) sampleRate * (double) out.bpm / 60.0);
    out.pitchCents = std::clamp ((int) std::lround (s.semitones * 100.0 + ((double) s.cents - 0.5) * 200.0), -1200, 1200);
    // the slices in their start order, each on its own key (Slicer 2's root + index law kept whatever the root)
    std::vector<int> order;
    for (int i = 0; i < (int) s.slices.size(); ++i)
        order.push_back (i);
    std::stable_sort (order.begin(), order.end(), [&s] (int a, int b) { return s.slices[(std::size_t) a].start < s.slices[(std::size_t) b].start; });
    out.slices.clear();
    std::map<int, int> fades; // (the most common fade-out, in ms)
    for (const auto i : order)
    {
        const auto& c = s.slices[(std::size_t) i];
        fslicer::Slice x;
        x.name = c.name.empty() ? std::to_string (i + 1) : c.name;
        x.position = std::max (0, c.start);
        x.key = std::clamp (sliceKey (s, i), 0, 127);
        x.flags = (c.playMode & 4) != 0 ? 1 : 0;
        out.slices.push_back (std::move (x));
        ++fades[std::clamp ((int) std::lround (c.fadeOutSeconds * 1000.0f), 0, 100)];
    }
    if (out.slices.empty())
        out.slices.push_back ({});
    if (! fades.empty())
        out.fadeOutMs = std::max_element (fades.begin(), fades.end(), [] (const auto& a, const auto& b) { return a.second < b.second; })->first;
    // play to the sample's end only when every slice does (Fruity Slicer has one switch for all)
    out.playToEnd = ! s.slices.empty() && std::all_of (s.slices.begin(), s.slices.end(), [] (const Slice& c) { return (c.playMode & 2) != 0; }) ? 1 : 0;
    return out;
}

std::vector<std::string> approximations (const State& s)
{
    std::vector<std::string> out;
    const auto any = [&s] (auto test) { return std::any_of (s.slices.begin(), s.slices.end(), test); };
    const auto near = [] (float a, float b) { return std::abs (a - b) < 1.0e-3f; };
    if (any ([&] (const Slice& c) { return ! near (c.gain, 0.7694f) || ! near (c.pan, 0.5f); }))
        out.push_back ("per-slice gain / pan");
    if (any ([&] (const Slice& c) { return c.transpose != 0 || ! near (c.detune, 0.5f); }))
        out.push_back ("per-slice transpose / detune");
    if (any ([] (const Slice& c) { return c.filterType != 0; }) || s.filterType != 0)
        out.push_back ("filters");
    if (any ([&] (const Slice& c) { return ! near (c.attack, 0.0f) || ! near (c.hold, 0.0f) || ! near (c.decay, 0.5f) || ! near (c.sustain, 1.0f) || ! near (c.release, 0.1f); }))
        out.push_back ("per-slice envelopes");
    if (any ([] (const Slice& c) { return (c.playMode & 1) != 0; }))
        out.push_back ("one-shot slices");
    if (any ([] (const Slice& c) { return c.output >= 0; }) || s.output != 0)
        out.push_back ("outputs");
    if (s.chromaticSlice >= 0)
        out.push_back ("chromatic slice mode");
    if (s.timeMode != 0)
        out.push_back ("tempo sync");
    if (s.monophonic)
        out.push_back ("monophonic");
    if (s.trackCount > 1)
        out.push_back ("tracks after the first");
    // slice ends: Fruity Slicer plays each slice to the next one
    {
        auto sorted = s.slices;
        std::stable_sort (sorted.begin(), sorted.end(), [] (const Slice& a, const Slice& b) { return a.start < b.start; });
        for (std::size_t i = 0; i + 1 < sorted.size(); ++i)
            if (sorted[i].end != sorted[i + 1].start && (sorted[i].playMode & 2) == 0)
            {
                out.push_back ("slice ends");
                break;
            }
    }
    {
        const auto modes = [] (const Slice& c) { return c.playMode & 2; };
        if (! s.slices.empty() && any ([&] (const Slice& c) { return modes (c) != modes (s.slices.front()); }))
            out.push_back ("play to the sample's end on some slices only");
    }
    return out;
}

std::vector<std::uint8_t> embeddedWav (const State& s)
{
    std::vector<std::uint8_t> w;
    if (s.embedded.empty() || s.embedded.front().empty() || s.embeddedRate <= 0)
        return w;
    const auto channels = (std::uint16_t) s.embedded.size();
    const auto frames = (std::uint32_t) s.embedded.front().size();
    const auto put = [&w] (const void* p, std::size_t n) { w.insert (w.end(), (const std::uint8_t*) p, (const std::uint8_t*) p + n); };
    const auto u32 = [&put] (std::uint32_t v) { put (&v, 4); };
    const auto u16 = [&put] (std::uint16_t v) { put (&v, 2); };
    const auto data = (std::uint32_t) frames * channels * 4u;
    put ("RIFF", 4);
    u32 (36 + data);
    put ("WAVEfmt ", 8);
    u32 (16);
    u16 (3); // IEEE float
    u16 (channels);
    u32 ((std::uint32_t) s.embeddedRate);
    u32 ((std::uint32_t) s.embeddedRate * channels * 4u);
    u16 ((std::uint16_t) (channels * 4));
    u16 (32);
    put ("data", 4);
    u32 (data);
    w.reserve (w.size() + data);
    for (std::uint32_t i = 0; i < frames; ++i)
        for (std::uint16_t c = 0; c < channels; ++c)
        {
            const auto& ch = s.embedded[c];
            const float v = i < ch.size() ? ch[i] : 0.0f;
            put (&v, 4);
        }
    return w;
}

bool importChannel (ChannelDef& def, const std::vector<std::uint8_t>& bytes, const std::function<std::string (const std::string&)>& existing,
                    const std::function<std::string (const std::vector<std::uint8_t>&, const std::string&)>& saveEmbedded,
                    const std::function<std::int64_t (const std::string&)>& sampleFrames, std::vector<std::string>* notes)
{
    const auto state = parse (bytes);
    if (! state)
        return false;
    std::string path;
    std::int64_t frames = 0;
    int rate = 0;
    if (! state->embedded.empty() && saveEmbedded) // audio that only exists inside the project
    {
        path = saveEmbedded (embeddedWav (*state), def.name);
        frames = (std::int64_t) state->embedded.front().size();
        rate = state->embeddedRate;
    }
    if (path.empty() && ! state->path.empty() && existing)
    {
        path = existing (state->path);
        frames = 0;
        rate = 0;
    }
    if (path.empty())
        return false;
    if (frames <= 0 && sampleFrames)
        frames = sampleFrames (path);
    const auto converted = toFruitySlicer (*state, path, frames, rate);
    def.instrument = InstrumentKind::fruityslicer;
    def.pluginState = fslicer::write (converted);
    def.samplePath = path;
    if (frames > 0)
        fslicer::configureSampler (def, converted, frames);
    if (notes != nullptr)
        *notes = approximations (*state);
    return true;
}
} // namespace lynx::fslicer2
