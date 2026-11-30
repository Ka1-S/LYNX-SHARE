#include "core/LynxDrums.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/LynxBanks.h"
#include "core/ModelParams.h"

namespace lynx
{
namespace lynxdrums
{
namespace
{
EngineParam make (int index, const char* name, float low, float high, bool stepped = false)
{
    EngineParam p;
    p.index = index;
    p.name = name;
    p.low = low;
    p.high = high;
    p.stepped = stepped;
    return p;
}

const std::vector<EngineParam>& none()
{
    static const std::vector<EngineParam> empty;
    return empty;
}

// defaults by kind: the engine's constants before round 190sy (NaN = the drum has no such parameter)
constexpr float nan = std::numeric_limits<float>::quiet_NaN();
constexpr float kickDefaults[paramCount] = { 155.0f, 45.0f, 80.0f, 450.0f, 100.0f, nan, nan, nan, nan, nan };
constexpr float snareDefaults[paramCount] = { 240.0f, 180.0f, 30.0f, 220.0f, 100.0f, 50.0f, 70.0f, 15.0f, nan, nan };
constexpr float clapDefaults[paramCount] = { nan, nan, nan, 300.0f, 100.0f, nan, nan, 15.0f, 3.0f, 10.0f };
constexpr float hatDefaults[paramCount] = { nan, nan, nan, 60.0f, 100.0f, nan, nan, 15.0f, nan, nan };

const float* defaultsOf (InstrumentKind kind) noexcept
{
    switch (kind)
    {
        case InstrumentKind::kick: return kickDefaults;
        case InstrumentKind::snare: return snareDefaults;
        case InstrumentKind::clap: return clapDefaults;
        case InstrumentKind::hat: return hatDefaults;
        default: return nullptr;
    }
}

const EngineParam* paramOf (InstrumentKind kind, int index)
{
    return findEngineParam (params (kind), index);
}
} // namespace

bool isDrum (InstrumentKind kind) noexcept
{
    return kind == InstrumentKind::kick || kind == InstrumentKind::snare || kind == InstrumentKind::clap || kind == InstrumentKind::hat;
}

const std::vector<EngineParam>& params (InstrumentKind kind)
{
    static const std::vector<EngineParam> kick { make (param::maxFreq, "Max freq", 30.0f, 1000.0f), make (param::minFreq, "Min freq", 20.0f, 400.0f),
                                                 make (param::pitchDecay, "Pitch decay", 5.0f, 1000.0f), make (param::ampDecay, "Amp decay", 20.0f, 4000.0f),
                                                 make (param::level, "Level", 0.0f, 200.0f) };
    static const std::vector<EngineParam> snare { make (param::maxFreq, "Max freq", 60.0f, 2000.0f), make (param::minFreq, "Min freq", 40.0f, 1000.0f),
                                                  make (param::pitchDecay, "Pitch decay", 5.0f, 500.0f), make (param::ampDecay, "Amp decay", 20.0f, 2000.0f),
                                                  make (param::level, "Level", 0.0f, 200.0f), make (param::body, "Body", 0.0f, 100.0f),
                                                  make (param::snap, "Snap", 0.0f, 100.0f), make (param::tone, "Tone", 1.0f, 95.0f) };
    static const std::vector<EngineParam> clap { make (param::ampDecay, "Amp decay", 20.0f, 2000.0f), make (param::level, "Level", 0.0f, 200.0f),
                                                 make (param::tone, "Tone", 1.0f, 95.0f), make (param::snaps, "Snaps", 1.0f, 8.0f, true),
                                                 make (param::spread, "Spread", 2.0f, 40.0f) };
    static const std::vector<EngineParam> hat { make (param::ampDecay, "Amp decay", 10.0f, 1500.0f), make (param::level, "Level", 0.0f, 200.0f),
                                                make (param::tone, "Tone", 1.0f, 95.0f) };
    switch (kind)
    {
        case InstrumentKind::kick: return kick;
        case InstrumentKind::snare: return snare;
        case InstrumentKind::clap: return clap;
        case InstrumentKind::hat: return hat;
        default: return none();
    }
}

float defaultValue (InstrumentKind kind, int index) noexcept
{
    const auto* d = defaultsOf (kind);
    return d != nullptr && index >= 0 && index < paramCount ? d[index] : nan;
}

float value (const ChannelDef& channel, int index) noexcept
{
    const auto fallback = defaultValue (channel.instrument, index);
    const auto* p = paramOf (channel.instrument, index);
    if (p == nullptr || index >= (int) channel.modelParams.size())
        return fallback;
    const auto v = channel.modelParams[(std::size_t) index];
    if (! std::isfinite (v))
        return fallback;
    return std::clamp (v, p->low, p->high);
}

bool setValue (ChannelDef& channel, int index, float raw)
{
    const auto* p = paramOf (channel.instrument, index);
    if (p == nullptr || ! std::isfinite (raw))
        return false;
    if ((int) channel.modelParams.size() < paramCount)
    {
        const auto had = (int) channel.modelParams.size();
        channel.modelParams.resize ((std::size_t) paramCount);
        for (int i = had; i < paramCount; ++i)
        {
            const auto d = defaultValue (channel.instrument, i);
            channel.modelParams[(std::size_t) i] = std::isfinite (d) ? d : 0.0f;
        }
    }
    auto v = std::clamp (raw, p->low, p->high);
    if (p->stepped)
        v = std::round (v);
    channel.modelParams[(std::size_t) index] = v;
    return true;
}

void applyValue (InstrumentKind kind, Settings& s, int index, float raw) noexcept
{
    const auto* p = paramOf (kind, index);
    if (p == nullptr || ! std::isfinite (raw))
        return;
    const auto v = std::clamp (raw, p->low, p->high);
    switch (index)
    {
        case param::maxFreq: s.maxHz = (double) v; break;
        case param::minFreq: s.minHz = (double) v; break;
        case param::pitchDecay: s.pitchDecayMs = (double) v; break;
        case param::ampDecay: s.ampDecayMs = (double) v; break;
        case param::level: s.level = v / 100.0f; break;
        case param::body: s.body = v / 100.0f; break;
        case param::snap: s.snap = v / 100.0f; break;
        case param::tone: s.highPass = (100.0f - v) / 100.0f; break; // (15 % → 85 / 100 = 0.85f, the old constant)
        case param::snaps: s.snaps = (int) std::lround (v); break;
        case param::spread: s.spreadMs = (double) v; break;
        default: break;
    }
}

Settings settingsOf (InstrumentKind kind, const std::vector<float>& modelParams) noexcept
{
    Settings s;
    for (int i = 0; i < paramCount; ++i)
    {
        const auto d = defaultValue (kind, i);
        if (! std::isfinite (d))
            continue;
        const auto v = i < (int) modelParams.size() && std::isfinite (modelParams[(std::size_t) i]) ? modelParams[(std::size_t) i] : d;
        applyValue (kind, s, i, v);
    }
    return s;
}

const char* drumName (InstrumentKind kind) noexcept
{
    switch (kind)
    {
        case InstrumentKind::kick: return "Kick";
        case InstrumentKind::snare: return "Snare";
        case InstrumentKind::clap: return "Clap";
        case InstrumentKind::hat: return "Hat";
        default: return "";
    }
}
} // namespace lynxdrums

// --- automation tables (core/ModelParams.h)

namespace modelparams
{
namespace
{
std::optional<float> getDrum (const ChannelDef& c, const EngineParam& p)
{
    if (! lynxdrums::isDrum (c.instrument))
        return std::nullopt;
    const auto v = lynxdrums::value (c, p.index);
    return std::isfinite (v) ? std::optional<float> (v) : std::nullopt;
}

bool setDrum (ChannelDef& c, const EngineParam& p, float raw) { return lynxdrums::isDrum (c.instrument) && lynxdrums::setValue (c, p.index, raw); }
} // namespace

Table kickModelTable() { return { &lynxdrums::params (InstrumentKind::kick), &getDrum, &setDrum }; }
Table snareModelTable() { return { &lynxdrums::params (InstrumentKind::snare), &getDrum, &setDrum }; }
Table clapModelTable() { return { &lynxdrums::params (InstrumentKind::clap), &getDrum, &setDrum }; }
Table hatModelTable() { return { &lynxdrums::params (InstrumentKind::hat), &getDrum, &setDrum }; }
} // namespace modelparams

// --- preset banks (core/LynxBanks.h): a few starts per drum, LYNX's own; "Init" = the engine's defaults

namespace banks
{
namespace
{
struct Values
{
    int index;
    float value;
};

Preset drum (InstrumentKind, const char* category, const char* name, std::vector<Values> values, std::vector<std::string> tags)
{
    Preset p;
    p.name = name;
    p.category = category;
    p.tags = std::move (tags);
    p.apply = [values = std::move (values)] (ChannelDef& c) {
        c.modelParams.clear(); // (the defaults: the first value set fills them in; Init keeps none, as a new channel)
        for (const auto& v : values)
            lynxdrums::setValue (c, v.index, v.value);
    };
    return p;
}
} // namespace

using namespace lynxdrums::param;

std::vector<Preset> kickBank()
{
    constexpr auto k = InstrumentKind::kick;
    std::vector<Preset> b;
    b.push_back (drum (k, "Init", "Init", {}, { "kick" }));
    b.push_back (drum (k, "Kick", "Long 808", { { maxFreq, 120.0f }, { minFreq, 42.0f }, { pitchDecay, 110.0f }, { ampDecay, 1800.0f } }, { "kick", "808", "sub" }));
    b.push_back (drum (k, "Kick", "Punchy", { { maxFreq, 320.0f }, { minFreq, 55.0f }, { pitchDecay, 40.0f }, { ampDecay, 320.0f }, { level, 110.0f } }, { "kick", "punch" }));
    b.push_back (drum (k, "Kick", "Tight", { { maxFreq, 220.0f }, { minFreq, 60.0f }, { pitchDecay, 25.0f }, { ampDecay, 170.0f } }, { "kick", "short" }));
    b.push_back (drum (k, "Kick", "Deep", { { maxFreq, 110.0f }, { minFreq, 38.0f }, { pitchDecay, 140.0f }, { ampDecay, 900.0f } }, { "kick", "sub" }));
    b.push_back (drum (k, "Perc", "Low Tom", { { maxFreq, 160.0f }, { minFreq, 95.0f }, { pitchDecay, 160.0f }, { ampDecay, 500.0f } }, { "tom" }));
    b.push_back (drum (k, "Perc", "High Tom", { { maxFreq, 300.0f }, { minFreq, 180.0f }, { pitchDecay, 150.0f }, { ampDecay, 420.0f } }, { "tom" }));
    return b;
}

std::vector<Preset> snareBank()
{
    constexpr auto k = InstrumentKind::snare;
    std::vector<Preset> b;
    b.push_back (drum (k, "Init", "Init", {}, { "snare" }));
    b.push_back (drum (k, "Snare", "Tight", { { ampDecay, 140.0f }, { pitchDecay, 20.0f }, { snap, 80.0f }, { tone, 25.0f } }, { "snare", "short" }));
    b.push_back (drum (k, "Snare", "Fat", { { maxFreq, 200.0f }, { minFreq, 150.0f }, { pitchDecay, 60.0f }, { ampDecay, 320.0f }, { body, 75.0f } }, { "snare", "body" }));
    b.push_back (drum (k, "Snare", "Noisy", { { body, 25.0f }, { snap, 90.0f }, { ampDecay, 260.0f }, { tone, 30.0f } }, { "snare", "noise" }));
    b.push_back (drum (k, "Snare", "Rim", { { maxFreq, 900.0f }, { minFreq, 700.0f }, { pitchDecay, 12.0f }, { ampDecay, 60.0f }, { body, 90.0f }, { snap, 20.0f } }, { "rim" }));
    return b;
}

std::vector<Preset> clapBank()
{
    constexpr auto k = InstrumentKind::clap;
    std::vector<Preset> b;
    b.push_back (drum (k, "Init", "Init", {}, { "clap" }));
    b.push_back (drum (k, "Clap", "Wide", { { snaps, 4.0f }, { spread, 14.0f }, { ampDecay, 380.0f } }, { "clap" }));
    b.push_back (drum (k, "Clap", "Tight", { { snaps, 2.0f }, { spread, 6.0f }, { ampDecay, 160.0f }, { tone, 25.0f } }, { "clap", "short" }));
    b.push_back (drum (k, "Clap", "Room", { { snaps, 3.0f }, { spread, 12.0f }, { ampDecay, 900.0f }, { tone, 10.0f } }, { "clap", "room" }));
    b.push_back (drum (k, "Perc", "Snap", { { snaps, 1.0f }, { ampDecay, 90.0f }, { tone, 40.0f } }, { "snap" }));
    return b;
}

std::vector<Preset> hatBank()
{
    constexpr auto k = InstrumentKind::hat;
    std::vector<Preset> b;
    b.push_back (drum (k, "Init", "Init", {}, { "hat" }));
    b.push_back (drum (k, "Hat", "Open", { { ampDecay, 450.0f } }, { "hat", "open" }));
    b.push_back (drum (k, "Hat", "Tick", { { ampDecay, 30.0f }, { tone, 40.0f } }, { "hat", "closed" }));
    b.push_back (drum (k, "Hat", "Dark", { { ampDecay, 90.0f }, { tone, 5.0f } }, { "hat", "closed" }));
    b.push_back (drum (k, "Cymbal", "Crash", { { ampDecay, 1400.0f }, { tone, 10.0f }, { level, 80.0f } }, { "cymbal", "crash" }));
    return b;
}
} // namespace banks
} // namespace lynx
